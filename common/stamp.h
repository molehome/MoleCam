// A number drawn into a test picture as 16 black or white blocks, so a delay can be measured from one end to the other.
#pragma once
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace molecam {
// Milliseconds on a clock that every program on the computer shares.
inline uint16_t StampNow() {
    return uint16_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}
inline void WriteStamp(uint8_t* luma, uint32_t w, uint32_t h, uint16_t value) {
    for (uint32_t y = h - h / 16; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) luma[size_t{y} * w + x] = value >> (15 - x * 16 / w) & 1 ? 235 : 16;
}
// Reads it from a picture that fills the area left..left+w. False if the blocks are not there.
inline bool ReadStamp(const uint8_t* luma, uint32_t pitch, uint32_t left, uint32_t w, uint32_t h, uint16_t& value) {
    const uint8_t* row = luma + size_t{h - h / 32} * pitch + left;
    value = 0;
    for (uint32_t i = 0; i < 16; ++i) {
        const uint8_t v = row[(2 * i + 1) * w / 32];
        if (v > 60 && v < 190) return false;
        value = uint16_t(value << 1 | (v >= 190));
    }
    return true;
}
}  // namespace molecam
