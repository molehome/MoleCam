#include "image.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

namespace molecam {
namespace {

struct Rect { uint32_t x, y, w, h; };

// The largest even-sized area of the target with the source's shape.
Rect Fit(uint32_t sw, uint32_t sh, uint32_t dw, uint32_t dh) {
    uint64_t w = dw, h = uint64_t{dw} * sh / sw;
    if (h > dh) { h = dh; w = uint64_t{dh} * sw / sh; }
    // A sliver of a bar from rounding looks like a fault, so fill it.
    if (dw - w <= 4) w = dw;
    if (dh - h <= 4) h = dh;
    w = std::max<uint64_t>(w & ~1ull, 2);
    h = std::max<uint64_t>(h & ~1ull, 2);
    return {uint32_t((dw - w) / 2) & ~1u, uint32_t((dh - h) / 2) & ~1u, uint32_t(w), uint32_t(h)};
}

struct Step { uint32_t a, b, f; };  // blend sample a with b, f out of 256

std::vector<Step> Steps(uint32_t from, uint32_t to) {
    std::vector<Step> steps(to);
    for (uint32_t i = 0; i < to; ++i) {
        int64_t at = (int64_t(2 * i + 1) * from * 128) / to - 128;  // centre to centre, in 1/256ths
        at = std::clamp<int64_t>(at, 0, int64_t(from - 1) * 256);
        uint32_t a = uint32_t(at >> 8);
        steps[i] = {a, std::min(a + 1, from - 1), uint32_t(at & 255)};
    }
    return steps;
}

// Bilinear resize of one plane with `channels` interleaved bytes per pixel.
void Resize(const uint8_t* src, size_t srcPitch, uint32_t sw, uint32_t sh,
            uint8_t* dst, ptrdiff_t dstPitch, uint32_t dw, uint32_t dh, uint32_t channels) {
    if (sw == dw && sh == dh) {
        for (uint32_t y = 0; y < dh; ++y) std::memcpy(dst + ptrdiff_t(y) * dstPitch, src + y * srcPitch, size_t{dw} * channels);
        return;
    }
    const auto xs = Steps(sw, dw), ys = Steps(sh, dh);
    for (uint32_t y = 0; y < dh; ++y) {
        const uint8_t* top = src + ys[y].a * srcPitch;
        const uint8_t* low = src + ys[y].b * srcPitch;
        const uint32_t fy = ys[y].f;
        uint8_t* row = dst + ptrdiff_t(y) * dstPitch;
        for (uint32_t x = 0; x < dw; ++x) {
            const Step s = xs[x];
            for (uint32_t c = 0; c < channels; ++c) {
                const uint32_t a = s.a * channels + c, b = s.b * channels + c;
                const uint32_t t = top[a] * (256 - s.f) + top[b] * s.f;
                const uint32_t l = low[a] * (256 - s.f) + low[b] * s.f;
                *row++ = uint8_t((t * (256 - fy) + l * fy + 32768) >> 16);
            }
        }
    }
}

bool Usable(const Frame& f) { return ValidSize(f.width, f.height) && f.nv12.size() >= Nv12Size(f.width, f.height); }

// 5x7 letters, one byte per row, leftmost pixel in bit 4.
const uint8_t* Glyph(char c) {
    static const uint8_t letters[26][7] = {
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},
        {31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,2,18,12},
        {17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,17,25,21,19,17,17},{14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
        {17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},{17,17,17,10,4,4,4},
        {31,1,2,4,8,16,31}};
    return c >= 'A' && c <= 'Z' ? letters[c - 'A'] : nullptr;
}

void DrawText(Frame& f, const char* text, uint32_t scale, uint32_t top, uint8_t luma) {
    const uint32_t width = uint32_t(std::strlen(text)) * 6 * scale - scale;
    uint32_t left = f.width > width ? (f.width - width) / 2 : 0;
    for (; *text; ++text, left += 6 * scale) {
        const uint8_t* glyph = Glyph(*text);
        if (!glyph) continue;
        for (uint32_t y = 0; y < 7 * scale && top + y < f.height; ++y)
            for (uint32_t x = 0; x < 5 * scale && left + x < f.width; ++x)
                if (glyph[y / scale] >> (4 - x / scale) & 1) f.nv12[size_t{top + y} * f.width + left + x] = luma;
    }
}

}  // namespace

void WriteNv12(const Frame& src, const Target& out) {
    uint8_t* chroma = out.data + ptrdiff_t(out.height) * out.pitch;
    const Rect r = Usable(src) ? Fit(src.width, src.height, out.width, out.height) : Rect{0, 0, 0, 0};
    if (r.w != out.width || r.h != out.height) {
        for (uint32_t y = 0; y < out.height; ++y) std::memset(out.data + ptrdiff_t(y) * out.pitch, 16, out.width);
        for (uint32_t y = 0; y < out.height / 2; ++y) std::memset(chroma + ptrdiff_t(y) * out.pitch, 128, out.width);
    }
    if (!r.w) return;
    Resize(src.nv12.data(), src.width, src.width, src.height,
           out.data + ptrdiff_t(r.y) * out.pitch + r.x, out.pitch, r.w, r.h, 1);
    Resize(src.nv12.data() + size_t{src.width} * src.height, src.width, src.width / 2, src.height / 2,
           chroma + ptrdiff_t(r.y / 2) * out.pitch + r.x, out.pitch, r.w / 2, r.h / 2, 2);
}

void WriteYuy2(const Frame& src, const Target& out) {
    thread_local std::vector<uint8_t> scaled;
    const uint8_t* nv12 = src.nv12.data();
    if (src.width != out.width || src.height != out.height || !Usable(src)) {
        scaled.resize(Nv12Size(out.width, out.height));
        WriteNv12(src, {scaled.data(), ptrdiff_t(out.width), out.width, out.height});
        nv12 = scaled.data();
    }
    const uint8_t* chroma = nv12 + size_t{out.width} * out.height;
    for (uint32_t y = 0; y < out.height; ++y) {
        const uint8_t* l = nv12 + size_t{y} * out.width;
        const uint8_t* c = chroma + size_t{y / 2} * out.width;
        uint8_t* d = out.data + ptrdiff_t(y) * out.pitch;
        for (uint32_t x = 0; x < out.width; x += 2, d += 4) {
            d[0] = l[x]; d[1] = c[x]; d[2] = l[x + 1]; d[3] = c[x + 1];
        }
    }
}

bool UnpackNv12(const uint8_t* data, size_t length, uint32_t w, uint32_t h, std::vector<uint8_t>& out) {
    if (!data || !ValidSize(w, h) || length < Nv12Size(w, h)) return false;
    // Trust the extra rows only if they account for the length exactly and are a normal rounding.
    size_t rows = length * 2 / (size_t{w} * 3);
    if (rows * w * 3 / 2 != length || rows > h + 64) rows = h;
    out.resize(Nv12Size(w, h));
    const size_t luma = size_t{w} * h;
    std::memcpy(out.data(), data, luma);
    std::memcpy(out.data() + luma, data + rows * w, luma / 2);
    return true;
}

Frame LoadPicture(const std::filesystem::path& file, uint32_t w, uint32_t h) {
    Frame f;
    f.width = w; f.height = h;
    f.nv12.resize(Nv12Size(w, h));
    std::ifstream in(file, std::ios::binary);
    if (!in.read(reinterpret_cast<char*>(f.nv12.data()), std::streamsize(f.nv12.size()))) return {};
    return f;
}

Frame Fill(const Frame& from, uint32_t w, uint32_t h) {
    Frame f;
    f.width = w; f.height = h;
    f.nv12.resize(Nv12Size(w, h));
    const float k = std::max(float(w) / float(from.width), float(h) / float(from.height));
    const int n = std::max(1, int(std::ceil(1 / k)));  // enough readings for each point when shrinking
    const auto plane = [&](const uint8_t* s, uint8_t* d, uint32_t sw, uint32_t sh, uint32_t dw, uint32_t dh, int ch) {
        const float left = (float(sw) - float(dw) / k) / 2, top = (float(sh) - float(dh) / k) / 2;
        for (uint32_t y = 0; y < dh; ++y) for (uint32_t x = 0; x < dw; ++x) for (int c = 0; c < ch; ++c) {
            float sum = 0;
            for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) {
                const float px = std::clamp(left + (float(x) + (float(i) + 0.5f) / float(n)) / k - 0.5f, 0.0f, float(sw) - 1.001f);
                const float py = std::clamp(top + (float(y) + (float(j) + 0.5f) / float(n)) / k - 0.5f, 0.0f, float(sh) - 1.001f);
                const uint32_t ix = uint32_t(px), iy = uint32_t(py);
                const float fx = px - float(ix), fy = py - float(iy);
                const uint8_t *a = s + (size_t{iy} * sw + ix) * ch + c, *b = a + size_t{sw} * ch;
                sum += (a[0] * (1 - fx) + a[ch] * fx) * (1 - fy) + (b[0] * (1 - fx) + b[ch] * fx) * fy;
            }
            *d++ = uint8_t(sum / float(n * n) + 0.5f);
        }
    };
    plane(from.nv12.data(), f.nv12.data(), from.width, from.height, w, h, 1);
    plane(from.nv12.data() + size_t{from.width} * from.height, f.nv12.data() + size_t{w} * h, from.width / 2, from.height / 2, w / 2, h / 2, 2);
    return f;
}

static Frame behind_cards;
void UseCardPicture(const std::filesystem::path& pictures) { behind_cards = LoadPicture(pictures / "molehill.nv12", 960, 540); }
uint32_t CardRow(uint32_t h) { return behind_cards.nv12.empty() ? h / 2 : h / 5; }

const char* CardText(Status status) {
    switch (status) {
        case Status::Starting: return "STARTING";
        case Status::NoApp: return "MOLECAM IS NOT RUNNING";
        case Status::NoCamera: return "NO CAMERA FOUND";
        case Status::CameraBusy: return "CAMERA IS IN USE";
        case Status::CameraBlocked: return "CAMERA ACCESS IS BLOCKED";
        case Status::Paused: return "VIDEO PAUSED";
        case Status::NoBlur: return "BLUR IS NOT AVAILABLE";
        default: return "CAMERA STOPPED";
    }
}

Frame DrawCard(Status status, uint32_t w, uint32_t h) {
    Frame f;
    if (!ValidSize(w, h)) return f;
    if (status == Status::Starting) {  // plain black: it is up for a moment whenever a call opens the camera
        f.width = w; f.height = h;
        f.nv12.assign(Nv12Size(w, h), 128);
        std::fill_n(f.nv12.begin(), size_t{w} * h, uint8_t(16));
        return f;
    }
    if (behind_cards.nv12.empty()) {
        f.width = w; f.height = h;
        f.nv12.resize(Nv12Size(w, h));
        for (uint32_t y = 0; y < h; ++y) std::memset(&f.nv12[size_t{y} * w], int(30 + 26 * y / h), w);
        for (size_t i = size_t{w} * h; i < f.nv12.size(); i += 2) { f.nv12[i] = 140; f.nv12[i + 1] = 122; }  // slate blue
    } else {
        f = Fill(behind_cards, w, h);
        for (size_t i = 0; i < size_t{w} * h; ++i) f.nv12[i] = uint8_t(std::min(16 + (f.nv12[i] - 16) * 3 / 4, 200));  // so that the words stand out
    }
    const char* text = CardText(status);
    const uint32_t length = uint32_t(std::strlen(text));
    const uint32_t scale = std::max(1u, std::min(w * 8 / 10 / (length * 6), h / (behind_cards.nv12.empty() ? 60 : 110)));
    const uint32_t row = CardRow(h);
    DrawText(f, text, scale, row > 4 * scale ? row - 7 * scale / 2 : 0, 225);
    return f;
}

void DrawPattern(Frame& f, uint32_t w, uint32_t h, uint32_t tick) {
    static const uint8_t bars[8][3] = {{180,128,128},{162,44,142},{131,156,44},{112,72,58},{84,184,198},{65,100,212},{35,212,114},{16,128,128}};
    f.width = w; f.height = h;
    f.nv12.resize(Nv12Size(w, h));
    const uint32_t ball = h / 8, bx = tick * 8 % (w - ball), by = h / 2 - ball / 2;
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            const bool inside = x >= bx && x < bx + ball && y >= by && y < by + ball;
            f.nv12[size_t{y} * w + x] = inside ? 235 : bars[x * 8 / w][0];
        }
    uint8_t* c = &f.nv12[size_t{w} * h];
    for (uint32_t y = 0; y < h / 2; ++y)
        for (uint32_t x = 0; x < w; x += 2) { *c++ = bars[x * 8 / w][1]; *c++ = bars[x * 8 / w][2]; }
}

int ScoreMode(uint32_t w, uint32_t h, double fps, bool uncompressed) {
    if (!ValidSize(w, h) || !(fps >= 5)) return -1;
    int score = 10000;
    score -= int(std::abs(double(h) - 1080) * 2);                          // 1080p first
    score -= int(std::abs(double(w) / h - 16.0 / 9) * 1500);               // widescreen, as calls are
    score -= int(fps < 29 ? (30 - fps) * 150 : std::min(fps - 30, 60.0));  // smooth matters more than sharp
    return std::max(0, score + (uncompressed ? 20 : 0));
}

}  // namespace molecam
