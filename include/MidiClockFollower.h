#pragma once
// MIDI clock follower for STRUM (.goal/strum-plan.md, release 2, section 2.3). Host-side only and pure:
// the app feeds it the clock bytes it reads on CLOCK IN, each with a QueryPerformanceCounter time in
// microseconds, and asks it for the tempo and for the time of any clock tick, past or future. Nothing
// here reads a port, a timer or the system clock, so the tests drive it with made-up times.
//
// MIDI clock is 24 ticks (0xF8) to the quarter note. 0xFA start and 0xFB continue mean RUNNING; 0xFC stop
// means STOPPED (the last tempo is kept: question 1, Q219); 0xFF reset forgets everything. Song position,
// active sensing and every other byte are not this header's business.
//
// The line. Each tick has a number (0, 1, 2 ... from the last reset; ticks that were lost are still
// counted when the app knows of them) and an arrival time. A least-squares line through the last ticks
// gives the time of any tick, and its slope gives the tempo. It goes through the last kShort ticks (four
// beats) while they scatter less than kWideScatterUs, and through the last kRing (eight beats) when they
// scatter more: a host that sends its clock once per audio block bunches the ticks to the block, and the
// longer line averages that out, while a clean clock keeps the shorter line, which follows a tempo ramp
// more closely. The same line finds the ticks that do not fit:
// - an outlier (more than 3 times the scatter from the line, never less than 2 ms) is counted but left
//   out; nothing is left out before the line has kRejectFrom ticks;
// - kRunToRestart outliers in a row on the same side of the line are a real tempo change: the line
//   restarts from them;
// - after start or continue, after a gap with no ticks (isLost's time) and after ticks the app lost, the
//   next tick starts a new line, so time spent stopped is never measured. The last slope is kept until
//   the new line has kMinLine ticks of its own.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace midiclock {

enum class ClockState : uint8_t { None, Running, Stopped };
// What the display's clock readout shows (ChordsGui.h): the tempo, STOPPED (the tempo is kept), or "--".
enum class ClockShow : uint8_t { NoTempo, Tempo, Stopped };

inline constexpr int kTicksPerQuarter = 24;

class MidiClockFollower {
public:
    static constexpr int kRing = 192;          // the most ticks in the line (eight beats)
    static constexpr int kShort = 96;          // the line while the ticks scatter little (four beats)
    static constexpr double kWideScatterUs = 2000.0;
    static constexpr int kMinLine = 12;        // ticks before a new line's own slope is used (half a beat)
    static constexpr int kRejectFrom = 48;     // ticks in the line before outliers are left out (two beats)
    static constexpr int kRunToRestart = 12;   // outliers in a row on one side that restart the line
    static constexpr double kMinOutlierUs = 2000.0;
    static constexpr int64_t kMinLostUs = 250000;
    static constexpr int kLostTicks = 4;

    // One 0xF8 that arrived at `us`. lostBefore: ticks the app knows it lost just before this one (its
    // ring filled up). They are counted, so tick numbers stay right, and the line restarts here.
    void tick(int64_t us, uint32_t lostBefore = 0) {
        count_ += lostBefore;
        const int64_t n = count_++;
        if (state_ == ClockState::None) state_ = ClockState::Running;
        if (lostBefore || (haveLast_ && us - lastUs_ > lostAfterUs())) newLine_ = true;
        haveLast_ = true, lastUs_ = us;
        if (newLine_) { beginLine(n, us); return; }
        const double x = static_cast<double>(n - baseN_), y = static_cast<double>(us - baseUs_);
        if (size_ >= kRejectFrom && haveLs_) {
            const double r = y - (lsA_ + lsB_ * x);
            if (std::fabs(r) > std::max(3.0 * sigma_, kMinOutlierUs)) {
                ++rejected_;
                const int side = r > 0 ? 1 : -1;
                if (side != runSide_) runSide_ = side, runLen_ = 0;
                runN_[runLen_] = n, runUs_[runLen_] = us;
                if (++runLen_ >= kRunToRestart) restartFromRun();
                return;
            }
        }
        runLen_ = 0, runSide_ = 0;
        push(x, y);
        refit();
    }
    void start() { state_ = ClockState::Running, newLine_ = true; }
    void cont() { start(); }
    void stop() { if (state_ != ClockState::None) state_ = ClockState::Stopped; }
    // 0xFF, the port lost or reopened: forget everything, the kept tempo too.
    void reset() { *this = MidiClockFollower{}; }

    ClockState state() const { return state_; }
    int64_t ticks() const { return count_; }
    // Microseconds per tick: the line's slope, or the kept one while a new line is too short. 0: none.
    double usPerTick() const { return lineOk_ ? b_ : keptSlope_; }
    bool hasTempo() const { return usPerTick() > 0; }
    double bpm() const { const double u = usPerTick(); return u > 0 ? 60e6 / (kTicksPerQuarter * u) : 0.0; }
    // No tick for max(250 ms, 4 ticks at the current tempo). False before the first tick.
    bool isLost(int64_t nowUs) const { return haveLast_ && nowUs - lastUs_ > lostAfterUs(); }
    int64_t lostAfterUs() const {
        return std::max<int64_t>(kMinLostUs, static_cast<int64_t>(std::llround(kLostTicks * usPerTick())));
    }
    // Whether tickAtUs and timeOfTickUs describe the host's current run: RUNNING, a line with ticks since
    // the last start, and not lost. A strum places notes in ticks only then.
    bool canPlaceInTicks(int64_t nowUs) const {
        return state_ == ClockState::Running && lineOk_ && !newLine_ && !isLost(nowUs);
    }
    // The line, both ways. Only meaningful while hasLine(); after a stop it carries on at the last tempo.
    bool hasLine() const { return lineOk_; }
    double tickAtUs(int64_t us) const {
        return (static_cast<double>(us - baseUs_) - a_) / b_ + static_cast<double>(baseN_);
    }
    int64_t timeOfTickUs(double tick) const {
        return baseUs_ + static_cast<int64_t>(std::llround(a_ + b_ * (tick - static_cast<double>(baseN_))));
    }
    ClockShow show(int64_t nowUs) const {
        if (!hasTempo()) return ClockShow::NoTempo;
        return state_ == ClockState::Running && !isLost(nowUs) ? ClockShow::Tempo : ClockShow::Stopped;
    }

    // For tests and the status line: lines begun, ticks left out, the least-squares slope and scatter.
    int lines() const { return lines_; }
    int rejected() const { return rejected_; }
    double lsUsPerTick() const { return haveLs_ ? lsB_ : 0.0; }
    double scatterUs() const { return sigma_; }

private:
    void beginLine(int64_t n, int64_t us) {
        size_ = 0, head_ = 0, runLen_ = 0, runSide_ = 0, newLine_ = false, ++lines_;
        baseN_ = n, baseUs_ = us;
        push(0.0, 0.0);
        refit();
    }
    void restartFromRun() {
        const int k = runLen_;
        beginLine(runN_[0], runUs_[0]);
        for (int i = 1; i < k; ++i)
            push(static_cast<double>(runN_[i] - baseN_), static_cast<double>(runUs_[i] - baseUs_));
        refit();
    }
    void push(double x, double y) {
        if (size_ < kRing) {
            const int i = (head_ + size_) % kRing;
            x_[i] = x, y_[i] = y, ++size_;
        } else {
            x_[head_] = x, y_[head_] = y, head_ = (head_ + 1) % kRing;
        }
    }
    double px(int i) const { return x_[(head_ + i) % kRing]; }
    double py(int i) const { return y_[(head_ + i) % kRing]; }

    // A least-squares line through the last k points (relative to the line's base), its scatter included.
    bool fitLast(int k, double& a, double& b, double& sigma) const {
        const int from = size_ - k;
        double mx = 0, my = 0;
        for (int i = from; i < size_; ++i) mx += px(i), my += py(i);
        mx /= k, my /= k;
        double sxx = 0, sxy = 0;
        for (int i = from; i < size_; ++i) sxx += (px(i) - mx) * (px(i) - mx), sxy += (px(i) - mx) * (py(i) - my);
        if (k < 2 || sxx <= 0) return false;
        b = sxy / sxx, a = my - b * mx;
        double ss = 0;
        for (int i = from; i < size_; ++i) { const double r = py(i) - (a + b * px(i)); ss += r * r; }
        sigma = k > 2 ? std::sqrt(ss / (k - 2)) : 0.0;
        return true;
    }
    void refit() {
        haveLs_ = fitLast(std::min(size_, kShort), lsA_, lsB_, sigma_);
        if (haveLs_ && size_ > kShort && sigma_ > kWideScatterUs) haveLs_ = fitLast(size_, lsA_, lsB_, sigma_);
        if (!haveLs_) sigma_ = 0;
        if (haveLs_ && size_ >= kMinLine && lsB_ > 0) {
            keptSlope_ = b_ = lsB_, a_ = lsA_;
        } else if (keptSlope_ > 0) {
            // A new line too short for its own slope: the kept slope through the points' middle.
            double mx = 0, my = 0;
            for (int i = 0; i < size_; ++i) mx += px(i), my += py(i);
            b_ = keptSlope_, a_ = my / size_ - b_ * mx / size_;
        }
        lineOk_ = keptSlope_ > 0;
    }
    ClockState state_ = ClockState::None;
    int64_t count_ = 0, lastUs_ = 0, baseN_ = 0, baseUs_ = 0;
    bool haveLast_ = false, newLine_ = true, haveLs_ = false, lineOk_ = false;
    double x_[kRing] = {}, y_[kRing] = {};
    int size_ = 0, head_ = 0;
    double lsA_ = 0, lsB_ = 0, sigma_ = 0, a_ = 0, b_ = 0, keptSlope_ = 0;
    int64_t runN_[kRunToRestart] = {}, runUs_[kRunToRestart] = {};
    int runLen_ = 0, runSide_ = 0, lines_ = 0, rejected_ = 0;
};

}  // namespace midiclock
