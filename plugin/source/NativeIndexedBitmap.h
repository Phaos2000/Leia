#pragma once
#include "vstgui/lib/cbitmap.h"
#include "vstgui/lib/ccolor.h"
#include "vstgui/lib/platform/iplatformbitmap.h"
#include <array>
#include <cstring>
namespace leia::plugin {
// The accessor knows the native channel order. Sample each opaque palette
// entry once, then write its exact 4-byte value into the locked bitmap.
template <size_t N>
inline bool fillNativeIndexed(VSTGUI::CBitmapPixelAccess& pixels, const uint8_t* indices,
                              unsigned width, unsigned height, const uint32_t* palette) {
    auto* access = pixels.getPlatformBitmapPixelAccess();
    if (!access || width != pixels.getBitmapWidth() || height != pixels.getBitmapHeight()) return false;
    auto* address = access->getAddress();
    const size_t stride = access->getBytesPerRow();
    if (!address || stride < size_t(width) * sizeof(uint32_t) || !pixels.setPosition(0,0)) return false;
    std::array<uint32_t,N> native{};
    for (size_t i=0; i<N; ++i) {
        const auto rgb = palette[i];
        pixels.setColor(VSTGUI::CColor(uint8_t(rgb>>16),uint8_t(rgb>>8),uint8_t(rgb),255));
        pixels.getValue(native[i]);
    }
    for (unsigned y=0; y<height; ++y) {
        auto* dst = address + size_t(y)*stride;
        for (unsigned x=0; x<width; ++x) {
            const auto value = native[*indices++];
            std::memcpy(dst + size_t(x)*sizeof(value), &value, sizeof(value));
        }
    }
    return true;
}
} // namespace leia::plugin
