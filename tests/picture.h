#pragma once
#include <cstdio>
#include <cstdlib>
#include <string>

#include "image.h"

inline molecam::Frame Picture(const std::string& folder, const std::string& name) {
    molecam::Frame f;
    const bool woman = name == "woman_hands", hands = name == "left_hands";
    f.width = woman ? 320 : hands ? 480 : 368;
    f.height = woman ? 480 : hands ? 240 : 400;
    if (name == "fist") { f.width = 400; f.height = 384; }
    f.nv12.resize(molecam::Nv12Size(f.width, f.height));
    FILE* file = std::fopen((folder + "/" + name + ".nv12").c_str(), "rb");
    if (!file || std::fread(f.nv12.data(), 1, f.nv12.size(), file) != f.nv12.size() || std::fgetc(file) != EOF) {
        std::printf("Cannot read test picture %s\n", name.c_str());
        std::exit(2);
    }
    std::fclose(file);
    return f;
}

// The picture in the middle of a room with sharp stripes, so that blur is easy to measure.
inline molecam::Frame InRoom(const molecam::Frame& p, uint32_t w, uint32_t h) {
    molecam::Frame f;
    f.width = w; f.height = h;
    f.nv12.assign(molecam::Nv12Size(w, h), 128);
    for (uint32_t y = 0; y < h; ++y) for (uint32_t x = 0; x < w; ++x) f.nv12[size_t{y} * w + x] = (x / 8 + y / 8) % 2 ? 150 : 90;
    if (p.width > w || p.height > h) return f;
    const uint32_t x0 = (w - p.width) / 2 & ~1u, y0 = (h - p.height) & ~1u;
    for (uint32_t y = 0; y < p.height; ++y) std::copy_n(&p.nv12[size_t{y} * p.width], p.width, &f.nv12[size_t{y + y0} * w + x0]);
    for (uint32_t y = 0; y < p.height / 2; ++y)
        std::copy_n(&p.nv12[size_t{p.width} * p.height + size_t{y} * p.width], p.width, &f.nv12[size_t{w} * h + size_t{y + y0 / 2} * w + x0]);
    return f;
}
