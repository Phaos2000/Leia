// Host tests for QwertyKeys.h (playing Leia from the PC keyboard, pure core): the key map by scan
// code, octave limits, velocity and accent, the repeat filter, the notes-sounding set, releaseAll(),
// the overlapping rows, Alt key-ups, numpad / versus /, the panic keys and the chord-choice keys.
#include "QwertyKeys.h"
#include <stdio.h>
#include <vector>
using namespace mpk225;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

struct Msg {
    uint8_t note, velocity;
    bool on;
};
struct Sink {
    std::vector<Msg> m;
    void operator()(uint8_t n, uint8_t v, bool on) { m.push_back({n, v, on}); }
};

static QwertyKeyEvent down(uint8_t scan, bool repeat = false, bool shift = false) {
    QwertyKeyEvent e;
    e.scan = scan;
    e.down = true;
    e.repeat = repeat;
    e.shift = shift;
    return e;
}
static QwertyKeyEvent up(uint8_t scan) {
    QwertyKeyEvent e;
    e.scan = scan;
    e.down = false;
    return e;
}
static QwertyKeyEvent vkDown(uint8_t code, bool repeat = false) {
    QwertyKeyEvent e;
    e.vkey = code;
    e.scan = 0x7F;  // not a mapped scan code
    e.down = true;
    e.repeat = repeat;
    return e;
}

int main() {
    // ---- key map: every mapped key gives base + its offset; nothing else is mapped ----
    {
        QwertyKeys k;
        CHECK(k.octave == 3 && k.base() == 48 && k.velocity == 100 && k.accent == 127);
        const int lower[] = {0x2C, 0x1F, 0x2D, 0x20, 0x2E, 0x2F, 0x22, 0x30, 0x23, 0x31, 0x24, 0x32, 0x33, 0x26, 0x34, 0x27, 0x35};
        for (int i = 0; i < 17; ++i) CHECK(k.noteOf(static_cast<uint8_t>(lower[i]), false) == 48 + i);  // Z S X D ... /
        const int upper[] = {0x10, 0x03, 0x11, 0x04, 0x12, 0x13, 0x06, 0x14, 0x07, 0x15, 0x08, 0x16,
                             0x17, 0x0A, 0x18, 0x0B, 0x19, 0x1A, 0x0D, 0x1B};
        for (int i = 0; i < 20; ++i) CHECK(k.noteOf(static_cast<uint8_t>(upper[i]), false) == 60 + i);  // Q 2 W 3 ... ]
        unsigned mapped = 0;
        for (int s = 0; s < 128; ++s) mapped += QwertyKeys::offsetOf(static_cast<uint8_t>(s), false) >= 0;
        CHECK(mapped == 37);
        CHECK(QwertyKeys::offsetOf(0x21, false) < 0);  // F (scan 0x21) is a gap between D and G
        CHECK(QwertyKeys::offsetOf(0x05, false) < 0);  // 4 is a gap
        CHECK(QwertyKeys::offsetOf(0x39, false) < 0);  // Space
        CHECK(QwertyKeys::offsetOf(0x35, true) < 0);   // numpad / (same scan code as /, extended): never mapped
        for (int s = 0; s < 128; ++s) CHECK(QwertyKeys::offsetOf(static_cast<uint8_t>(s), true) < 0);
        Sink s;
        QwertyKeyEvent np = down(0x35);
        np.extended = true;
        np.vkey = 0x6F;
        CHECK(k.onKey(np, s) == QwertyAction::Velocity && s.m.empty());  // numpad / lowers velocity, plays nothing
        k.setVelocity(QwertyKeys::kVelocityDefault);
    }

    // ---- octave: numpad - / +, limits 0 and 8; top keys above note 127 are silent ----
    {
        QwertyKeys k;
        Sink s;
        for (int i = 0; i < 10; ++i) CHECK(k.onKey(vkDown(vk::kSubtract), s) == QwertyAction::Octave);
        CHECK(k.octave == 0 && k.base() == 12);
        for (int i = 0; i < 10; ++i) (void)k.onKey(vkDown(vk::kAdd), s);
        CHECK(k.octave == 8 && k.base() == 108);
        CHECK(k.noteOf(0x2C, false) == 108 && k.noteOf(0x10, false) == 120 && k.noteOf(0x14, false) == 127);
        CHECK(k.noteOf(0x07, false) == -1 && k.noteOf(0x1B, false) == -1);  // 6 would be 128, ] 139
        CHECK(k.onKey(down(0x1B), s) == QwertyAction::Handled);
        (void)k.onKey(vkDown(vk::kSubtract, true), s);          // a held - does not repeat
        CHECK(k.octave == 8);
        CHECK(s.m.empty());
        CHECK(!k.setOctave(8) && k.setOctave(-3) && k.octave == 0 && k.setOctave(99) && k.octave == 8);
    }

    // ---- velocity and accent ----
    {
        QwertyKeys k;
        Sink s;
        (void)k.onKey(down(0x2C), s);
        (void)k.onKey(down(0x2D, false, true), s);              // Shift: accent
        CHECK(s.m.size() == 2 && s.m[0].velocity == 100 && s.m[1].velocity == 127 && s.m[0].on && s.m[1].on);
        k.accent = 0;                                           // accent off: Shift plays the normal velocity
        k.velocity = 64;
        (void)k.onKey(down(0x2E, false, true), s);
        CHECK(s.m.size() == 3 && s.m[2].velocity == 64);
        k.velocity = 0;                                         // never a note-on with velocity 0
        (void)k.onKey(down(0x2F), s);
        CHECK(s.m.size() == 4 && s.m[3].velocity == 1);
    }

    // ---- repeat filter: down, down, down, up gives one note-on and one note-off ----
    {
        QwertyKeys k;
        Sink s;
        CHECK(k.onKey(down(0x2C), s) == QwertyAction::Note);
        CHECK(k.onKey(down(0x2C, true), s) == QwertyAction::Handled);
        CHECK(k.onKey(down(0x2C, true), s) == QwertyAction::Handled);
        CHECK(k.onKey(down(0x2C), s) == QwertyAction::Handled);  // no repeat flag but already down
        CHECK(k.onKey(up(0x2C), s) == QwertyAction::Note);
        CHECK(s.m.size() == 2 && s.m[0].on && s.m[0].note == 48 && !s.m[1].on && s.m[1].note == 48 && s.m[1].velocity == 0);
        CHECK(k.onKey(up(0x2C), s) == QwertyAction::Handled && s.m.size() == 2);  // a second key-up: nothing
    }

    // ---- held note: key down, octave changed, key up: the note-off is for the note played ----
    {
        QwertyKeys k;
        Sink s;
        (void)k.onKey(down(0x2E), s);                           // C: E3 = 52
        (void)k.onKey(vkDown(vk::kAdd), s);
        CHECK(k.noteOf(0x2E, false) == 64);
        (void)k.onKey(up(0x2E), s);
        CHECK(s.m.size() == 2 && s.m[1].note == 52 && !s.m[1].on);
    }

    // ---- focus loss: three held keys, three note-offs; later key-up and autorepeat send nothing ----
    {
        QwertyKeys k;
        Sink s;
        (void)k.onKey(down(0x2C), s);
        (void)k.onKey(down(0x20), s);
        (void)k.onKey(down(0x10), s);
        CHECK(k.soundingCount() == 3);
        Sink off;
        CHECK(k.releaseAll(off) == 3);
        CHECK(off.m.size() == 3 && !off.m[0].on && !off.m[1].on && !off.m[2].on);
        CHECK(k.soundingCount() == 0 && !k.noteHeld(48) && !k.noteHeld(51) && !k.noteHeld(60));
        Sink after;
        CHECK(k.onKey(up(0x20), after) == QwertyAction::Handled);
        CHECK(k.onKey(down(0x2C, true), after) == QwertyAction::Handled);  // autorepeat after focus returns
        CHECK(after.m.empty());
        CHECK(k.releaseAll(after) == 0 && after.m.empty());
        CHECK(k.onKey(down(0x2C), after) == QwertyAction::Note && after.m.size() == 1);  // a fresh press plays
    }

    // ---- the rows overlap: one note held by two keys ends with the last ----
    {
        QwertyKeys k;
        Sink s;
        CHECK(k.noteOf(0x33, false) == k.noteOf(0x10, false));  // , and Q are both 60
        (void)k.onKey(down(0x33), s);
        (void)k.onKey(down(0x10), s);
        CHECK(s.m.size() == 1 && k.noteHeld(60) && k.soundingCount() == 2);
        (void)k.onKey(up(0x33), s);
        CHECK(s.m.size() == 1 && k.noteHeld(60));
        (void)k.onKey(up(0x10), s);
        CHECK(s.m.size() == 2 && !s.m[1].on && s.m[1].note == 60);
        (void)k.onKey(down(0x33), s);
        (void)k.onKey(down(0x10), s);
        Sink off;
        CHECK(k.releaseAll(off) == 1 && off.m.size() == 1);    // one note-off for the shared note
    }

    // ---- Alt: no new notes, but a key-up with Alt held (WM_SYSKEYUP) still ends the chord ----
    {
        QwertyKeys k;
        Sink s;
        QwertyKeyEvent a = down(0x2C);
        a.alt = true;
        CHECK(k.onKey(a, s) == QwertyAction::Handled && s.m.empty());
        (void)k.onKey(down(0x2D), s);
        QwertyKeyEvent u = up(0x2D);
        u.alt = true;
        CHECK(k.onKey(u, s) == QwertyAction::Note && s.m.size() == 2 && !s.m[1].on);
        QwertyKeyEvent f4 = vkDown(0x73);
        f4.alt = true;
        CHECK(k.onKey(f4, s) == QwertyAction::None);            // Alt+F4 stays Windows' own
    }

    // ---- panic keys and chord-choice keys ----
    {
        QwertyKeys k;
        Sink s;
        CHECK(k.onKey(vkDown(vk::kPause), s) == QwertyAction::Panic);
        CHECK(k.onKey(vkDown(vk::kPause, true), s) == QwertyAction::Handled);
        CHECK(k.onKey(vkDown(vk::kEnd), s) == QwertyAction::None);
        k.panicKey2 = vk::kEnd;
        CHECK(k.onKey(vkDown(vk::kEnd), s) == QwertyAction::Panic);
        CHECK(k.onKey(vkDown(vk::kUp), s) == QwertyAction::SelectUp);
        CHECK(k.onKey(vkDown(vk::kUp, true), s) == QwertyAction::SelectUp);  // held arrows keep stepping
        CHECK(k.onKey(vkDown(vk::kDown), s) == QwertyAction::SelectDown);
        CHECK(k.onKey(vkDown(vk::kLeft), s) == QwertyAction::GroupLeft);
        CHECK(k.onKey(vkDown(vk::kRight), s) == QwertyAction::GroupRight);
        CHECK(k.onKey(vkDown(vk::kReturn), s) == QwertyAction::KeepLast);
        CHECK(k.onKey(vkDown(vk::kReturn, true), s) == QwertyAction::Handled);
        CHECK(k.onKey(vkDown(vk::kBack), s) == QwertyAction::UndoPin);
        CHECK(k.onKey(vkDown(0x41), s) == QwertyAction::None);  // an unmapped key
        CHECK(s.m.empty());
        uint8_t code = 9;
        CHECK(panicKeyFromName("pause", code) && code == vk::kPause);
        CHECK(panicKeyFromName("f12", code) && code == vk::kF12);
        CHECK(panicKeyFromName("none", code) && code == 0);
        code = 9;
        CHECK(!panicKeyFromName("space", code) && code == 9 && !panicKeyFromName("", code));
        for (const QwertyKeyName& n : kPanicKeyNames) {
            uint8_t c = 0xFF;
            CHECK(panicKeyFromName(n.name, c) && std::string(panicKeyName(c)) == n.name);
        }
    }

    // ---- audit 2026-11-28: Escape and F10 panic, Ctrl+Z/Y, Page Up/Down, Insert, velocity, number pad ----
    {
        QwertyKeys k;
        Sink s;
        CHECK(k.panicKey2 == vk::kEscape);
        CHECK(k.onKey(vkDown(vk::kEscape), s) == QwertyAction::Panic);  // the default second panic key
        k.panicKey = vk::kF10;
        QwertyKeyEvent f10 = vkDown(vk::kF10);  // Windows sends F10 as a system key, but Alt is not held
        CHECK(k.onKey(f10, s) == QwertyAction::Panic);
        f10.alt = true;
        CHECK(k.onKey(f10, s) == QwertyAction::Panic);  // panic works with Alt held too
        QwertyKeyEvent cz = down(0x2C);  // Ctrl+Z: UNDO LIST, and no C note
        cz.vkey = 'Z';
        cz.ctrl = true;
        CHECK(k.onKey(cz, s) == QwertyAction::UndoList && s.m.empty() && !k.soundingCount());
        cz.repeat = true;
        CHECK(k.onKey(cz, s) == QwertyAction::Handled);
        QwertyKeyEvent cy = down(0x15);
        cy.vkey = 'Y';
        cy.ctrl = true;
        CHECK(k.onKey(cy, s) == QwertyAction::RedoList && s.m.empty());
        QwertyKeyEvent cx = down(0x2D);  // Ctrl+X: a note key, silent
        cx.vkey = 'X';
        cx.ctrl = true;
        CHECK(k.onKey(cx, s) == QwertyAction::Handled && s.m.empty());
        QwertyKeyEvent pgUp = vkDown(vk::kPrior), pgDn = vkDown(vk::kNext);
        CHECK(k.onKey(pgUp, s) == QwertyAction::None);  // number pad 9 with Num Lock off: not an octave key
        pgUp.extended = pgDn.extended = true;
        CHECK(k.onKey(pgUp, s) == QwertyAction::Octave && k.octave == QwertyKeys::kOctaveDefault + 1);
        CHECK(k.onKey(pgDn, s) == QwertyAction::Octave && k.octave == QwertyKeys::kOctaveDefault);
        CHECK(k.onKey(vkDown(vk::kInsert), s) == QwertyAction::Store);
        CHECK(k.onKey(vkDown(vk::kInsert, true), s) == QwertyAction::Handled);
        CHECK(k.onKey(vkDown(vk::kDivide), s) == QwertyAction::Velocity && k.velocity == 90);
        CHECK(k.onKey(vkDown(vk::kMultiply), s) == QwertyAction::Velocity && k.velocity == 100);
        k.velocity = 125;
        (void)k.onKey(vkDown(vk::kMultiply), s);
        CHECK(k.velocity == 127);
        k.velocity = 5;
        (void)k.onKey(vkDown(vk::kDivide), s);
        CHECK(k.velocity == 1);
        CHECK(s.m.empty());
        const uint8_t kNum[8] = {0x4F, 0x50, 0x51, 0x4B, 0x4C, 0x4D, 0x47, 0x48};  // number pad 1-8
        for (int i = 0; i < 8; ++i) CHECK(numpadMemoryKey(kNum[i], false) == i + 1 && numpadMemoryKey(kNum[i], true) == 0);
        CHECK(numpadMemoryKey(0x49, false) == 0 && numpadMemoryKey(0x52, false) == 0 && numpadMemoryKey(0x2C, false) == 0);
    }

    // ---- AZERTY / QWERTZ: same physical keys, same notes (the map never looks at the letter) ----
    {
        QwertyKeys k;
        Sink s;
        QwertyKeyEvent e = down(0x10);  // AZERTY's A sits where QWERTY's Q is
        e.vkey = 'A';
        (void)k.onKey(e, s);
        QwertyKeyEvent y = down(0x2C);  // QWERTZ's Y sits where QWERTY's Z is
        y.vkey = 'Y';
        (void)k.onKey(y, s);
        CHECK(s.m.size() == 2 && s.m[0].note == 60 && s.m[1].note == 48);
    }

    {
        QwertyKeys k; Sink s;
        auto f10=vkDown(vk::kF10);
        CHECK(k.onKey(f10,s)==QwertyAction::ToggleChords);
        f10.repeat=true;
        CHECK(k.onKey(f10,s)==QwertyAction::Handled);
        CHECK(s.m.empty());
    }
    if (failures) { printf("qwerty keys: %d failures\n", failures); return 1; }
    printf("qwerty keys: ok\n");
    return 0;
}
