// Compile-only Cortex-M3 check of the panel input headers with the register
// layer enabled. Never linked or run on a device by any build here.
#define MPK225_PANEL_INPUT_HW 1
#include "Mpk225Encoder.h"
#include "Mpk225KnobReader.h"
#include "Mpk225PanelButtons.h"
#include "Mpk225PanelControls.h"

static mpk225::Mpk225EncoderDecoder encoder;
static mpk225::Mpk225KnobReader knobs;
static mpk225::Mpk225PanelButtons buttons;
static mpk225::EmbeddedSmartChordController controller;
static mpk225::Mpk225PanelControls panel(controller);
static mpk225::Mpk225PadLeds leds;

extern "C" uint32_t mpk225_arm_panel_smoke(const uint8_t* chain, uint16_t adc, uint32_t ms) {
    panel.tick(ms);
    (void)panel.encoder(encoder.poll());
    const unsigned slot = knobs.nextSlot();
    mpk225::Mpk225KnobReader::selectMux(slot);
    (void)knobs.sample(slot, adc);
    const uint8_t changed = knobs.update();
    for (unsigned k = 0; k < mpk225::Mpk225KnobReader::kKnobs; ++k)
        if (changed & (1u << mpk225::Mpk225KnobReader::kKnobSlot[k])) (void)panel.knob(k, knobs.knobValue7(k));
    buttons.poll(chain);
    mpk225::PanelButtonEvent ev;
    while (buttons.nextEvent(ev)) (void)panel.button(ev.index, ev.pressed);
    (void)panel.consume({0xFF, 90, 60, 0});
    panel.updateLights(leds);
    (void)leds.refresh();
    return controller.queuedMessages() + encoder.count();
}
