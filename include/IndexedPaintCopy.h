#pragma once
#include "ChordsGui.h"
#include <cstring>
namespace chordsgui {
// Copy a nonempty already-clipped window rectangle into an 8-bit top-down DIB.
// Rows are padded to four bytes. Scratch storage is retained across paints.
inline void copyIndexedPaintRect(const Canvas& cv, int k, int dx0, int dy0, int w, int h,
                                 std::vector<uint8_t>& px, std::vector<int>& col) {
    const int stride = (w + 3) & ~3;
    px.resize(static_cast<size_t>(stride) * static_cast<size_t>(h));
    if (k == 1) {
        for (int y = 0; y < h; ++y) {
            auto* d = px.data() + static_cast<size_t>(y) * stride;
            std::memcpy(d, cv.px.data() + static_cast<size_t>(dy0 + y) * cv.w + dx0, w);
            std::fill(d + w, d + stride, uint8_t{0});
        }
        return;
    }
    col.resize(static_cast<size_t>(w));
    for (int x = 0; x < w; ++x) col[x] = (dx0 + x) / k;
    int prev = -1;
    for (int y = 0; y < h; ++y) {
        const int row = (dy0 + y) / k;
        auto* d = px.data() + static_cast<size_t>(y) * stride;
        if (row == prev) { std::memcpy(d, d - stride, stride); continue; }
        const auto* s = cv.px.data() + static_cast<size_t>(row) * cv.w;
        for (int x = 0; x < w; ++x) d[x] = s[col[x]];
        std::fill(d + w, d + stride, uint8_t{0});
        prev = row;
    }
}
}  // namespace chordsgui