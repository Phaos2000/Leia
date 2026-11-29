// Host tests for PlayAnywhere.h (PLAY ANYWHERE, pure core): what the low-level hook keeps and hands
// over, the key-up rule that keeps notes from sticking, autorepeat, modifiers, injected keys, the panic
// and toggle keys, disarming, the toggle-key and pad-form names, and the hook-loss witness. The hook
// is played by hand here (fakes only): decide() is fed what Windows would feed the hook, and the keys
// handed over go into QwertyKeys as Leia's window does.
#include "PlayAnywhere.h"
#include <stdio.h>
#include <vector>
using namespace mpk225;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static AnywhereKey key(uint8_t vkey, uint8_t scan, bool up = false) {
    AnywhereKey k;
    k.vkey = vkey;
    k.scan = scan;
    k.up = up;
    return k;
}
static bool kept(const AnywhereVerdict& v) { return v.swallow && v.post; }
static bool passed(const AnywhereVerdict& v) { return !v.swallow && !v.post; }

struct Msg {
    uint8_t note, velocity;
    bool on;
};

int main() {
    // Off: nothing is kept, nothing handed over (and in Leia there is no hook at all).
    {
        PlayAnywhere p;
        CHECK(passed(p.decide(key('Q', 0x10))));
        CHECK(passed(p.decide(key('Q', 0x10, true))));
        CHECK(p.keptCount() == 0);
    }
    // On: every note-row key and numpad - / + is kept and handed over; other keys pass.
    {
        PlayAnywhere p;
        p.arm();
        unsigned n = 0;
        for (const QwertyKeyCap& c : kLowerWhite) n += kept(p.decide(key('A', c.scan)));
        for (const QwertyKeyCap& c : kLowerBlack) n += kept(p.decide(key('A', c.scan)));
        for (const QwertyKeyCap& c : kUpperWhite) n += kept(p.decide(key('A', c.scan)));
        for (const QwertyKeyCap& c : kUpperBlack) n += kept(p.decide(key('A', c.scan)));
        CHECK(n == 37 && p.keptCount() == 37);
        p.disarm();
        p.arm();
        CHECK(kept(p.decide(key('Z', 0x2C))));
        CHECK(kept(p.decide(key('S', 0x1F))));
        CHECK(kept(p.decide(key('Q', 0x10))));
        CHECK(kept(p.decide(key('2', 0x03))));
        CHECK(kept(p.decide(key(0xBB, 0x0D))));  // = (VK_OEM_PLUS)
        CHECK(kept(p.decide(key(vk::kSubtract, 0x4A))));
        CHECK(kept(p.decide(key(vk::kAdd, 0x4E))));
        CHECK(p.keptCount() == 7);
        CHECK(passed(p.decide(key('A', 0x1E))));          // A is not a note key
        CHECK(passed(p.decide(key('1', 0x02))));
        CHECK(passed(p.decide(key(vk::kReturn, 0x1C))));
        CHECK(passed(p.decide(key(vk::kUp, 0x48))));      // arrows are the window's
        CHECK(passed(p.decide(key(vk::kBack, 0x0E))));
        CHECK(passed(p.decide(key(vk::kInsert, 0x52))));
        CHECK(passed(p.decide(key(vk::kNext, 0x51))));    // Page Down stays the window's
        AnywhereKey slash = key(vk::kDivide, 0x35);       // numpad / shares / 's scan code, extended
        slash.extended = true;
        CHECK(passed(p.decide(slash)));
        CHECK(passed(p.decide(key(0x20, 0x39))));         // Space
    }
    // A kept key-down's key-up is kept and handed over, even with Ctrl down since; a key-up of a key
    // that was not kept passes.
    {
        PlayAnywhere p;
        p.arm();
        CHECK(kept(p.decide(key('Z', 0x2C))));
        CHECK(kept(p.decide(key('Z', 0x2C, true))));
        CHECK(p.keptCount() == 0);
        CHECK(passed(p.decide(key('Z', 0x2C, true))));    // a second key-up: nothing kept any more
        AnywhereKey ctrlQ = key('Q', 0x10);
        CHECK(kept(p.decide(key('X', 0x2D))));
        ctrlQ.mods = true;
        CHECK(passed(p.decide(ctrlQ)));                  // Ctrl+Q is the window's
        AnywhereKey xUp = key('X', 0x2D, true);
        xUp.mods = true;
        CHECK(kept(p.decide(xUp)));                      // X went down kept: its key-up follows
        ctrlQ.up = true;
        CHECK(passed(p.decide(ctrlQ)));
    }
    // Autorepeat: the repeats of a kept key are kept but not handed over.
    {
        PlayAnywhere p;
        p.arm();
        CHECK(kept(p.decide(key('C', 0x2E))));
        const AnywhereVerdict r = p.decide(key('C', 0x2E));
        CHECK(r.swallow && !r.post);
        CHECK(kept(p.decide(key('C', 0x2E, true))));
    }
    // Modifiers and injected keys pass; the toggle key always passes (its hotkey must see it).
    {
        PlayAnywhere p;
        p.arm();
        AnywhereKey altZ = key('Z', 0x2C);
        altZ.mods = true;
        CHECK(passed(p.decide(altZ)));
        AnywhereKey inj = key('Z', 0x2C);
        inj.injected = true;
        CHECK(passed(p.decide(inj)));
        AnywhereKey own = key('Z', 0x2C);
        own.own = true;
        CHECK(passed(p.decide(own)));                    // Leia's own window in front: it takes the key
        CHECK(kept(p.decide(key('X', 0x2D))));
        AnywhereKey ownUp = key('X', 0x2D, true);
        ownUp.own = true;
        CHECK(kept(p.decide(ownUp)));                    // kept elsewhere, let go over Leia: still ended
        CHECK(passed(p.decide(key(vk::kScroll, 0x46))));
        p.toggleKey = 0x77;                               // F8 as the toggle key
        CHECK(passed(p.decide(key(0x77, 0x42))));
        p.panicKey = 0x77;                                // a panic key that is also the toggle: toggle wins
        CHECK(passed(p.decide(key(0x77, 0x42))));
    }
    // Panic keys pass to the window and are handed to Leia once per press (not for each repeat).
    {
        PlayAnywhere p;
        p.arm();
        AnywhereVerdict v = p.decide(key(vk::kEscape, 0x01));
        CHECK(!v.swallow && v.post);
        v = p.decide(key(vk::kEscape, 0x01));             // repeat
        CHECK(passed(v));
        CHECK(passed(p.decide(key(vk::kEscape, 0x01, true))));
        v = p.decide(key(vk::kEscape, 0x01));
        CHECK(!v.swallow && v.post);
        AnywhereKey ctrlPause = key(vk::kPause, 0x45);
        ctrlPause.mods = true;
        v = p.decide(ctrlPause);
        CHECK(!v.swallow && v.post);                     // stops the notes with a modifier held too
    }
    // Off while keys are down: nothing waits for their key-ups any more; Leia ends the notes.
    {
        PlayAnywhere p;
        p.arm();
        (void)p.decide(key('Z', 0x2C));
        (void)p.decide(key('Q', 0x10));
        CHECK(p.keptCount() == 2);
        p.disarm();
        CHECK(p.keptCount() == 0);
        CHECK(passed(p.decide(key('Z', 0x2C, true))));
        CHECK(passed(p.decide(key('Q', 0x10))));
    }
    // The fake hook into QwertyKeys, as the window plays it: note-on, repeat ignored, note-off,
    // octave keys; and every held note ends on disarm.
    {
        PlayAnywhere p;
        QwertyKeys q;
        std::vector<Msg> out;
        auto emit = [&](uint8_t n, uint8_t v, bool on) { out.push_back({n, v, on}); };
        auto feed = [&](const AnywhereKey& k) {
            const AnywhereVerdict v = p.decide(k);
            if (!v.post) return;
            QwertyKeyEvent e;
            e.vkey = k.vkey;
            e.scan = k.scan;
            e.extended = k.extended;
            e.down = !k.up;
            (void)q.onKey(e, emit);
        };
        p.arm();
        feed(key('Z', 0x2C));
        feed(key('Z', 0x2C));                             // repeat: kept, not handed over
        CHECK(out.size() == 1 && out[0].on && out[0].note == 48);
        feed(key(vk::kAdd, 0x4E));
        feed(key(vk::kAdd, 0x4E, true));
        CHECK(q.octave == 4);
        feed(key('Z', 0x2C, true));                       // ends the note it started, octave or not
        CHECK(out.size() == 2 && !out[1].on && out[1].note == 48);
        feed(key('Q', 0x10));
        feed(key('W', 0x11));
        CHECK(out.size() == 4 && out[2].note == 72 && out[3].note == 74);
        p.disarm();
        CHECK(q.releaseAll(emit) == 2);
        CHECK(out.size() == 6 && !out[4].on && !out[5].on);
        CHECK(q.soundingCount() == 0);
    }
    // Names.
    {
        uint8_t code = 1;
        CHECK(anywhereToggleFromName("scrolllock", code) && code == vk::kScroll);
        CHECK(anywhereToggleFromName("f9", code) && code == 0x78);
        CHECK(anywhereToggleFromName("none", code) && code == 0);
        code = 5;
        CHECK(!anywhereToggleFromName("pause", code) && code == 5);
        CHECK(anywhereToggleIndex(vk::kScroll) == 0 && anywhereToggleIndex(0x77) == 1 && anywhereToggleIndex(0) == 3);
        CHECK(anywhereToggleIndex(0x55) == 0);
        AnywhereForm f = AnywhereForm::Strip;
        CHECK(anywhereFormFromName("hide", f) && f == AnywhereForm::Hide);
        CHECK(!anywhereFormFromName("big", f) && f == AnywhereForm::Hide);
        CHECK(std::string(anywhereFormName(AnywhereForm::Strip)) == "strip");
        CHECK(std::string(anywhereFormLabel(AnywhereForm::Hide)) == "HIDE");
    }
    // The witness: with the hook alive it never fires, whether raw input sees kept keys or not.
    {
        HookWitness w;
        const int z = anywhereIndex(0x2C, false);
        // Raw input sees every key, after the hook.
        w.onHook(z, 1000); w.onRaw(z, 1001);
        CHECK(!w.lost(1100));
        CHECK(!w.lost(2000));
        // Raw input before the hook (order is not promised).
        w.onRaw(z, 3000);
        CHECK(!w.lost(3050));                            // within the grace time
        w.onHook(z, 3010);
        CHECK(!w.lost(4000));
        // Raw input never sees kept keys: the hook runs ahead and is levelled when quiet.
        for (int i = 0; i < 20; ++i) w.onHook(z, 5000 + i);
        CHECK(!w.lost(6000));
        // The hook is gone: raw input sees a key the hook did not.
        w.onRaw(z, 7000);
        CHECK(!w.lost(7100));
        CHECK(w.lost(7300));
        w.reset();
        CHECK(!w.lost(9000));
    }

    if (failures) { printf("play anywhere: %d failures\n", failures); return 1; }
    printf("play anywhere: ok\n");
    return 0;
}
