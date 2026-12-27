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

// Someone clapping: the hand on the left of left_hands.nv12 and its mirror image, their palms `gap` pixels apart. Turned hands look
// narrow, and moving ones are blurred over the distance they travel while the picture is taken.
inline molecam::Frame Clap(const molecam::Frame& hands, float gap, float travel, float narrow, uint32_t w = 1280, uint32_t h = 720) {
    molecam::Frame none, f = InRoom(none, w, h);
    const int wide = 230, tall = int(hands.height), looks = 5;
    for (int y = 0; y < tall; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            const uint32_t py = h - uint32_t(tall) - 60 + uint32_t(y);
            float sum[3] = {}, cover = 0;
            for (int i = 0; i < looks; ++i) {
                const float apart = gap + travel * (float(i) / (looks - 1) - 0.5f), side = float(x) - w / 2.0f;
                for (const float d : {-side, side}) {  // from the middle, for each hand
                    const int from = int(105 - (d - apart / 2) / narrow);  // the middle of its palm is 105 across
                    if (from < 0 || from >= wide) continue;
                    const uint8_t l = hands.nv12[size_t(y) * hands.width + from];
                    if (l > 215) continue;  // the white behind it
                    const uint8_t* c = &hands.nv12[size_t{hands.width} * tall + size_t(y / 2) * hands.width + (from & ~1)];
                    sum[0] += l; sum[1] += c[0]; sum[2] += c[1];
                    ++cover;
                    break;
                }
            }
            if (!cover) continue;
            uint8_t& l = f.nv12[size_t{py} * w + x];
            l = uint8_t((sum[0] + l * (looks - cover)) / looks);
            if (!(x & 1) && !(py & 1))
                for (int k = 0; k < 2; ++k) { uint8_t& c = f.nv12[size_t{w} * h + size_t{py / 2} * w + x + k]; c = uint8_t((sum[k + 1] + c * (looks - cover)) / looks); }
        }
    return f;
}
