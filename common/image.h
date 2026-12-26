// Picture handling with no Windows in it, so it can be tested anywhere. All pictures are NV12.
#pragma once
#include <cstdint>
#include <filesystem>
#include <vector>

#include "protocol.h"

namespace molecam {

struct Frame {
    uint32_t width = 0, height = 0;
    uint64_t sequence = 0;
    std::vector<uint8_t> nv12;  // tightly packed
};

// Where a converted picture is written. Pitch is in bytes; for NV12 the colour plane follows `height` rows of `pitch`.
struct Target {
    uint8_t* data;
    ptrdiff_t pitch;
    uint32_t width, height;
};

// Fits `src` inside the target without distorting it, with black bars if the shapes differ.
void WriteNv12(const Frame& src, const Target& out);
void WriteYuy2(const Frame& src, const Target& out);

// Copies a contiguous NV12 buffer that may have extra rows after the picture (decoders round 1080 up to 1088).
bool UnpackNv12(const uint8_t* data, size_t length, uint32_t w, uint32_t h, std::vector<uint8_t>& out);

// A raw NV12 file of a known size. Empty if it cannot be read.
Frame LoadPicture(const std::filesystem::path& file, uint32_t w, uint32_t h);
// The picture at another size, filling it, with whatever does not fit cut off evenly.
Frame Fill(const Frame& from, uint32_t w, uint32_t h);

// The picture sent when there is no live one.
Frame DrawCard(Status status, uint32_t w, uint32_t h);
const char* CardText(Status status);
uint32_t CardRow(uint32_t h);  // a row that runs through the words
// What cards are drawn over, from now on: the molehill in this folder. Without it they are plain. Call before drawing any.
void UseCardPicture(const std::filesystem::path& pictures);

// A moving test pattern, for machines without a webcam.
void DrawPattern(Frame& frame, uint32_t w, uint32_t h, uint32_t tick);

// How well a camera mode suits a call; the highest wins. Below zero means unusable.
int ScoreMode(uint32_t w, uint32_t h, double fps, bool uncompressed);

}  // namespace molecam
