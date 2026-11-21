#pragma once
// MPK225 firmware-update request ("update mode"), reproduced from stock
// Akai MPK225 v1.02 (application image at 0x08006000). Byte-exact model of:
//   0x080147FC  universal SysEx filter (per cable, swallows F0 7E ...)
//   0x08018BBC  cable filter: cable 0/1 -> 0x08017658, cable 2 -> DIN
//   0x08018CB0  CIN dispatcher (one SysEx state shared by all cables)
//   0x08018A20  append into the 0x800-byte buffer at 0x200035B8
//   0x0800E078  parser (F0 47 dd mm cmd lenHi lenLo ... F7)
//   0x08012B4C  consume
//   0x08010D68  handover: USB disconnect, write boot token, wait, jump
// No heap, no exceptions, no LCD/pad/knob/chord dependency. Hardware is
// reached only through the Hal template parameter. Behaviour on the real
// MPK225 is UNVERIFIED (see docs/FIRMWARE_AUDIT_2026-11.md section 12).
#include <stddef.h>
#include <stdint.h>

namespace mpk225 {
namespace update_mode {

constexpr uint8_t kAkaiId = 0x47;
constexpr uint8_t kModelMpk225 = 0x23;   // pin-strap code 1, USB PID 0x0023
constexpr uint8_t kModelMpk249 = 0x24;   // pin-strap codes 2 and 4
constexpr uint8_t kModelMpk261 = 0x25;   // pin-strap code 3
constexpr uint8_t kCommandEnterUpdate = 0x72;
constexpr unsigned kBufferCapacity = 0x800;
constexpr uint32_t kTokenPageAddress = 0x08033800u;
constexpr unsigned kFlashPageBytes = 0x800;
constexpr uint8_t kTokenBytes[4] = {0x01, 0x03, 0x02, 0x04};
// 0x08007CC6(10000): 10000 SysTick periods. v1.02 programs SysTick with
// LOAD 0x12BF and the core clock (0x08012EE0), so one tick is 4800 core
// cycles and the whole wait is 48,000,000 core cycles.
constexpr uint32_t kHandoverDelayTicks = 10000;
constexpr uint32_t kCoreCyclesPerTick = 4800;
constexpr uint32_t kHandoverDelayCoreCycles = kHandoverDelayTicks * kCoreCyclesPerTick;
constexpr uint32_t kBootVectorTable = 0x08000000u;
constexpr uint32_t kFlashClearFlags = 0x35;   // EOP|WRPRTERR|PGERR|BSY
constexpr unsigned kPacketsPerTransfer = 16;  // 64-byte bulk OUT endpoint

// Where v1.02 sends one USB-MIDI OUT packet before (or instead of) the
// update-request buffer.
enum class PacketRoute : uint8_t {
    Fed,              // passed to the SysEx dispatcher (may or may not append)
    Universal,        // swallowed by the F0 7E universal filter
    IdentityRequest,  // swallowed; v1.02 sends an identity reply (not modelled)
    ToDin,            // cable 2: forwarded to MIDI DIN, never reaches the buffer
    Handled,          // cable 0/1 realtime F8-FC, F2, or channel message
};

enum class ParseResult : uint8_t { Idle, Consumed, EnterUpdate };

// The 0x800-byte buffer is caller storage so the firmware can place it in
// a fixed, non-initialised RAM section (2 KB does not fit below the
// inherited DMA buffer at 0x20000C00). Its initial contents never matter:
// only appended bytes are read, and a request needs all 8 header bytes
// appended (total >= 8) before it can trigger.
using SysExStorage = uint8_t[kBufferCapacity];

class V102SysExAssembler {
public:
    explicit V102SysExAssembler(SysExStorage& storage) : buffer_(storage) {}

    // One 4-byte USB-MIDI event packet, in the order 0x08018C3C uses.
    PacketRoute feed(const uint8_t p[4]) {
        const uint8_t cable = static_cast<uint8_t>(p[0] >> 4);
        const uint8_t cin = static_cast<uint8_t>(p[0] & 0x0Fu);
        // 0x080147FC: checked first, cables 0-3 only.
        if (cable < 4) {
            if (cin == 4 && p[1] == 0xF0 && p[2] == 0x7E) {
                universal_[cable] = 1;
                return PacketRoute::Universal;
            }
            if (universal_[cable] == 1) {
                universal_[cable] = 0;
                return (cin == 7 && p[1] == 0x06 && p[2] == 0x01 && p[3] == 0xF7)
                           ? PacketRoute::IdentityRequest
                           : PacketRoute::Universal;
            }
        }
        // 0x08018BBC
        if (cable == 2) return PacketRoute::ToDin;
        if (cable < 2) {  // 0x08017658
            if (cin == 0x0F) {
                if (p[1] >= 0xF8 && p[1] <= 0xFC) return PacketRoute::Handled;
            } else if (cin == 2 || cin == 3) {
                if (p[1] == 0xF2) return PacketRoute::Handled;
            } else if (cin < 4 || cin > 7) {
                return PacketRoute::Handled;  // never touches SysEx state
            }
        }
        dispatch(cin, p + 1);
        return PacketRoute::Fed;
    }

    // 0x0800E078 for one complete buffer. `model` is this unit's model byte.
    ParseResult parse(uint8_t model = kModelMpk225) {
        if (!complete_) return ParseResult::Idle;
        const unsigned total = length_;
        const uint8_t* b = buffer_;
        if (b[0] != 0xF0 || b[1] != kAkaiId ||
            (b[3] != kModelMpk225 && b[3] != kModelMpk249 && b[3] != kModelMpk261)) {
            consume(total);
            return ParseResult::Consumed;
        }
        const unsigned payload = (static_cast<unsigned>(b[5]) << 7) + b[6];
        if (b[3] != model) {
            const unsigned need = payload + 8u;
            if (total >= need && sevenBit(b + 7, payload)) consume(need);
            else consume(total);
            return ParseResult::Consumed;
        }
        if (b[4] == kCommandEnterUpdate && payload == 0 && total >= 8)
            return ParseResult::EnterUpdate;
        // 0x72 with a payload or short message, and every command this
        // firmware does not implement (v1.02's own 0x70/0x76/... included),
        // discard the whole buffer like v1.02's unknown-command path.
        consume(total);
        return ParseResult::Consumed;
    }

    unsigned length() const { return length_; }
    bool complete() const { return complete_ != 0; }
    bool inSysEx() const { return state_ != 0; }
    const uint8_t* data() const { return buffer_; }
    // The handover reuses the buffer as its 2 KB flash page image.
    uint8_t* pageBuffer() { return buffer_; }

private:
    // 0x08018CB0
    void dispatch(uint8_t cin, const uint8_t* p) {
        switch (cin) {
        case 4: startOrContinue(p, 3); break;
        case 5: end(p, 1); break;
        case 6: end(p, 2); break;
        case 7: end(p, 3); break;
        case 0x0F:
            if (state_ == 1) {
                if (p[0] == 0xF7) end(p, 1);
                else append(p, 1, false);
            } else if (p[0] == 0xF0) {
                startOrContinue(p, 1);
            }
            break;
        default: break;
        }
    }
    // 0x08018C14
    void startOrContinue(const uint8_t* p, unsigned n) {
        if (state_ == 0) {
            if (p[0] != 0xF0) return;
            state_ = 1;
        }
        append(p, n, false);
    }
    // 0x08018BEC
    void end(const uint8_t* p, unsigned n) {
        if (state_ == 0 && p[0] != 0xF0) n = 0;
        append(p, n, true);
        state_ = 0;
    }
    // 0x08018A20
    void append(const uint8_t* p, unsigned n, bool markComplete) {
        if (length_ + n > kBufferCapacity) {
            length_ = 0;
        } else {
            for (unsigned i = 0; i < n; ++i) buffer_[length_ + i] = p[i];
            length_ = static_cast<uint16_t>(length_ + n);
        }
        if (markComplete) complete_ = 1;
    }
    // 0x08012B4C
    void consume(unsigned n) {
        if (n != 0 && n < length_) {
            const unsigned rest = length_ - n;
            uint8_t sawEnd = 0;
            for (unsigned i = 0; i < rest; ++i) {
                buffer_[i] = buffer_[n + i];
                if (buffer_[i] == 0xF7) sawEnd = 1;
            }
            complete_ = sawEnd;
        } else {
            complete_ = 0;
        }
        length_ = static_cast<uint16_t>(length_ - n);
    }
    // 0x080188D4
    static bool sevenBit(const uint8_t* p, unsigned n) {
        for (unsigned i = 0; i < n; ++i)
            if (p[i] & 0x80u) return false;
        return true;
    }

    uint8_t* buffer_;
    uint16_t length_ = 0;
    uint8_t complete_ = 0;
    uint8_t state_ = 0;
    uint8_t universal_[4]{};
};

// Halfword as 0x08008C30 forms it: low byte first.
constexpr uint16_t tokenHalfword(uint8_t lo, uint8_t hi) {
    return static_cast<uint16_t>(lo | (hi << 8));
}

// 0x08008B78(0x08033800, {1,3,2,4}, 4) followed by 0x08008C30.
// Returns true when the page was (re)written, false when it already held
// the token or the erase failed (the page is then left erased, as in v1.02).
template <class Hal>
bool writeBootToken(Hal& hal, uint8_t* page) {
    hal.readFlash(kTokenPageAddress, page, kFlashPageBytes);
    bool same = true;
    for (unsigned i = 0; i < 4; ++i)
        if (page[i] != kTokenBytes[i]) same = false;
    if (same) return false;
    for (unsigned i = 0; i < 4; ++i) page[i] = kTokenBytes[i];
    hal.flashUnlock();
    hal.flashClearFlags(kFlashClearFlags);
    const bool erased = hal.flashErasePage(kTokenPageAddress);
    bool written = false;
    if (erased) {
        hal.flashUnlock();
        hal.flashClearFlags(kFlashClearFlags);
        for (unsigned i = 0; i < kFlashPageBytes; i += 2) {
            if (!hal.flashProgramHalfword(kTokenPageAddress + i,
                                          tokenHalfword(page[i], page[i + 1])))
                break;
        }
        hal.flashLock();
        written = true;
    }
    hal.flashLock();
    return written;
}

// 0x08010D68, step for step. On hardware jumpToBootloader() does not return.
template <class Hal>
void performHandover(Hal& hal, uint8_t* page) {
    hal.usbDisconnect();                        // PD2 low, Out_PP 2 MHz
    (void)writeBootToken(hal, page);
    hal.delayTicks(kHandoverDelayTicks);        // 48,000,000 core cycles
    // Deliberate difference from v1.02 (brick-risk audit 2026-11): stop the
    // SysTick timer and clear its pending flag, as after a power-on reset, so
    // no app tick can fire through the bootloader vector table after VTOR moves.
    hal.stopSysTick();
    hal.nvicDisableAndClearAll();               // ISER=0, ICER/ICPR=~0
    hal.setVectorTable(kBootVectorTable);
    hal.jumpToBootloader(kBootVectorTable);     // MSP = [0x08000000], bx [0x08000004]
}

// Main-loop service. `Source` is callable as bool(uint8_t out[4]) and pops
// one host OUT packet. v1.02 re-arms the OUT endpoint only while no
// complete message is waiting, so packets are taken only in that state.
template <class Hal>
class UpdateModeHandler {
public:
    UpdateModeHandler(Hal& hal, SysExStorage& storage, uint8_t model = kModelMpk225)
        : hal_(hal), model_(model), sysex_(storage) {}

    PacketRoute feedPacket(const uint8_t p[4]) { return sysex_.feed(p); }

    ParseResult poll() {
        const ParseResult r = sysex_.parse(model_);
        if (r == ParseResult::EnterUpdate) {
            handedOver_ = true;
            performHandover(hal_, sysex_.pageBuffer());
        }
        return r;
    }

    template <class Source>
    ParseResult service(Source&& source) {
        if (!sysex_.complete()) {
            for (unsigned i = 0; i < kPacketsPerTransfer; ++i) {
                uint8_t packet[4]{};
                if (!source(packet)) break;
                (void)sysex_.feed(packet);
            }
        }
        return poll();
    }

    bool handedOver() const { return handedOver_; }
    const V102SysExAssembler& assembler() const { return sysex_; }

private:
    Hal& hal_;
    uint8_t model_;
    bool handedOver_ = false;
    V102SysExAssembler sysex_;
};

// Raw-register STM32F10x layer. Instantiated only in the MPK225 factory
// build (MPK225_FACTORY_KEYBED); host tests use a recording fake instead.
struct Stm32UpdateHal {
    static volatile uint32_t& reg(uint32_t address) {
        return *reinterpret_cast<volatile uint32_t*>(static_cast<uintptr_t>(address));
    }
    static constexpr uint32_t kGpiodCrl = 0x40011400u, kGpiodBsrr = 0x40011410u;
    static constexpr uint32_t kFlashKeyr = 0x40022004u, kFlashSr = 0x4002200Cu,
                              kFlashCr = 0x40022010u, kFlashAr = 0x40022014u;
    static constexpr uint32_t kEraseTimeout = 0x000B0000u, kProgramTimeout = 0x00002000u;

    void usbDisconnect() {
        reg(kGpiodBsrr) = 1u << (2 + 16);                        // PD2 = 0
        reg(kGpiodCrl) = (reg(kGpiodCrl) & ~(0xFu << 8)) | (0x2u << 8);
    }
    void readFlash(uint32_t address, uint8_t* out, unsigned n) {
        const volatile uint8_t* src =
            reinterpret_cast<const volatile uint8_t*>(static_cast<uintptr_t>(address));
        for (unsigned i = 0; i < n; ++i) out[i] = src[i];
    }
    void flashUnlock() {
        reg(kFlashKeyr) = 0x45670123u;
        reg(kFlashKeyr) = 0xCDEF89ABu;
    }
    void flashClearFlags(uint32_t flags) { reg(kFlashSr) = flags; }
    void flashLock() { reg(kFlashCr) |= 0x80u; }
    static bool waitFlash(uint32_t timeout) {
        while ((reg(kFlashSr) & 1u) && timeout) --timeout;
        return timeout != 0 && (reg(kFlashSr) & 0x14u) == 0;
    }
    bool flashErasePage(uint32_t address) {
        bool ok = waitFlash(kEraseTimeout);
        if (ok) {
            reg(kFlashCr) |= 0x02u;
            reg(kFlashAr) = address;
            reg(kFlashCr) |= 0x40u;
            ok = waitFlash(kEraseTimeout);
            reg(kFlashCr) &= ~0x02u;
        }
        return ok;
    }
    bool flashProgramHalfword(uint32_t address, uint16_t value) {
        bool ok = waitFlash(kProgramTimeout);
        if (ok) {
            reg(kFlashCr) |= 0x01u;
            *reinterpret_cast<volatile uint16_t*>(static_cast<uintptr_t>(address)) = value;
            ok = waitFlash(kProgramTimeout);
            reg(kFlashCr) &= ~0x01u;
        }
        return ok;
    }
    // Same core-cycle count as v1.02 (10000 x 4800), measured with the DWT
    // cycle counter, which is restored afterwards. Falls back to a counted
    // loop if the counter does not run.
    void delayTicks(uint32_t ticks) {
        const uint32_t cycles = ticks * kCoreCyclesPerTick;
        volatile uint32_t& demcr = reg(0xE000EDFCu);
        volatile uint32_t& ctrl = reg(0xE0001000u);
        volatile uint32_t& cyccnt = reg(0xE0001004u);
        const uint32_t oldDemcr = demcr, oldCtrl = ctrl;
        demcr = oldDemcr | (1u << 24);
        ctrl = oldCtrl | 1u;
        const uint32_t start = cyccnt;
        volatile uint32_t spin = 0;
        for (unsigned i = 0; i < 64; ++i) spin = spin + 1u;
        if (cyccnt != start) {
            while (static_cast<uint32_t>(cyccnt - start) < cycles) {}
        } else {
            for (uint32_t i = 0; i < cycles / 4u; ++i) spin = spin + 1u;
        }
        ctrl = oldCtrl;
        demcr = oldDemcr;
    }
    void nvicDisableAndClearAll() {
        reg(0xE000E100u) = 0; reg(0xE000E104u) = 0;
        reg(0xE000E180u) = 0xFFFFFFFFu; reg(0xE000E184u) = 0xFFFFFFFFu;
        reg(0xE000E280u) = 0xFFFFFFFFu; reg(0xE000E284u) = 0xFFFFFFFFu;
    }
    void stopSysTick() {
        reg(0xE000E010u) = 0;                   // SYST_CSR: counter and interrupt off
        reg(0xE000ED04u) = 1u << 25;            // ICSR.PENDSTCLR
    }
    void setVectorTable(uint32_t base) { reg(0xE000ED08u) = base & 0x1FFFFF80u; }
    // Enters the bootloader with the stack pointer a power-on reset would give
    // it (word 0 of its vector table). v1.02 jumps without setting it, which
    // leaves the stack wherever the application had it; ours sits at the top
    // of SRAM. Both registers are loaded before the stack is touched again.
    void jumpToBootloader(uint32_t base) {
        const uint32_t stack = reg(base);
        const uint32_t entry = reg(base + 4u);
#if defined(__arm__) || defined(__thumb__)
        __asm volatile("msr msp, %0\n\tbx %1" :: "r"(stack), "r"(entry) : "memory");
        for (;;) {}
#else
        (void)stack;
        reinterpret_cast<void (*)()>(static_cast<uintptr_t>(entry))();
#endif
    }
};

}  // namespace update_mode
}  // namespace mpk225
