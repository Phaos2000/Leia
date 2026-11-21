// Compile-only Cortex-M3 check of the firmware-update handler exactly as
// integration/patch_openklave.py wires it into kernel.c. Never linked into
// an image or run on a device by any build here.
#include "Mpk225UpdateMode.h"
#include "Mpk225UsbHardware.h"
#include <stdint.h>

namespace {
inline uint32_t primask() { uint32_t r; __asm volatile("mrs %0, primask" : "=r"(r)); return r; }
inline void irqOff() { __asm volatile("cpsid i" ::: "memory"); }
inline void setPrimask(uint32_t v) { __asm volatile("msr primask, %0" :: "r"(v) : "memory"); }
mpk225::Mpk225UsbHardware usb;
}

extern "C" {
__attribute__((used, aligned(4), section(".mpk225_update")))
uint8_t Mpk225UpdateModeBuffer[mpk225::update_mode::kBufferCapacity];
}
extern "C" __attribute__((noinline, used, noreturn))
void Mpk225EnterAkaiBootloader(uint32_t base) {
    mpk225::update_mode::Stm32UpdateHal{}.jumpToBootloader(base);
    while (1) {}
}
namespace {
struct BoardHal : mpk225::update_mode::Stm32UpdateHal {
    void jumpToBootloader(uint32_t base) { Mpk225EnterAkaiBootloader(base); }
};
}

extern "C" __attribute__((noinline, used)) void Mpk225UpdateModeService(uint8_t dinCable) {
    static BoardHal hal{};
    static mpk225::update_mode::UpdateModeHandler<BoardHal> handler{hal, Mpk225UpdateModeBuffer};
    (void)handler.service([dinCable](uint8_t* packet) -> bool {
        const uint32_t mask = primask();
        irqOff();
        mpk225::UsbMidiOutEvent event{};
        const bool got = dinCable < 4 ? usb.popHostMidiExceptCable(dinCable, event)
                                      : usb.popHostMidi(event);
        setPrimask(mask);
        if (got) for (unsigned i = 0; i < 4; ++i) packet[i] = event.data[i];
        return got;
    });
}
