#include "raster.h"

#include <algorithm>
#include <cmath>

namespace molecam {

Crew::Crew(unsigned helpers) {
    for (unsigned i = 0; i < helpers; ++i) helpers_.emplace_back([this] { Help(); });
}

Crew::~Crew() {
    { std::lock_guard hold(lock_); closing_ = true; }
    start_.notify_all();
    for (auto& t : helpers_) t.join();
}

void Crew::Help() {
    uint64_t seen = 0;
    std::unique_lock hold(lock_);
    for (;;) {
        start_.wait(hold, [&] { return closing_ || (job_ != seen && next_ < bands_); });
        if (closing_) return;
        seen = job_;
        while (next_ < bands_) {
            const uint32_t band = next_++;
            const auto* work = work_;
            const uint32_t a = uint32_t(uint64_t{rows_} * band / bands_), b = uint32_t(uint64_t{rows_} * (band + 1) / bands_);
            hold.unlock();
            (*work)(a, b);
            hold.lock();
            if (--left_ == 0) done_.notify_all();
        }
    }
}

void Crew::Rows(uint32_t rows, const std::function<void(uint32_t, uint32_t)>& work) {
    std::unique_lock hold(lock_);
    work_ = &work;
    rows_ = rows;
    bands_ = left_ = std::min<uint32_t>(rows, uint32_t(helpers_.size() + 1) * 2);
    next_ = 0;
    ++job_;
    start_.notify_all();
    while (next_ < bands_) {
        const uint32_t band = next_++;
        const uint32_t a = uint32_t(uint64_t{rows} * band / bands_), b = uint32_t(uint64_t{rows} * (band + 1) / bands_);
        hold.unlock();
        work(a, b);
        hold.lock();
        --left_;
    }
    done_.wait(hold, [&] { return left_ == 0; });
}

float Plane::Sample(float x, float y) const {
    x = std::clamp(x, 0.0f, float(w) - 1.001f);
    y = std::clamp(y, 0.0f, float(h) - 1.001f);
    const uint32_t ix = uint32_t(x), iy = uint32_t(y);
    const float fx = x - ix, fy = y - iy, *p = &at[size_t{iy} * w + ix];
    return (p[0] * (1 - fx) + p[1] * fx) * (1 - fy) + (p[w] * (1 - fx) + p[w + 1] * fx) * fy;
}

void BoxBlur(Plane& p, int radius, int passes, std::vector<float>& scratch) {
    if (radius < 1 || p.at.empty()) return;
    const int w = int(p.w), h = int(p.h), n = 2 * radius + 1;
    const float k = 1.0f / n;
    scratch.resize(size_t(w) * h + w);
    float* sum = scratch.data() + size_t(w) * h;
    for (int pass = 0; pass < passes; ++pass) {
        for (int y = 0; y < h; ++y) {
            const float* s = &p.at[size_t(y) * w];
            float* d = &scratch[size_t(y) * w];
            float t = 0;
            for (int i = -radius; i <= radius; ++i) t += s[std::clamp(i, 0, w - 1)];
            for (int x = 0; x < w; ++x) {
                d[x] = t * k;
                t += s[std::min(x + radius + 1, w - 1)] - s[std::max(x - radius, 0)];
            }
        }
        // Down the columns, but a whole row at a time, which suits memory far better.
        std::fill(sum, sum + w, 0.0f);
        for (int i = -radius; i <= radius; ++i) {
            const float* s = &scratch[size_t(std::clamp(i, 0, h - 1)) * w];
            for (int x = 0; x < w; ++x) sum[x] += s[x];
        }
        for (int y = 0; y < h; ++y) {
            float* d = &p.at[size_t(y) * w];
            const float *in = &scratch[size_t(std::min(y + radius + 1, h - 1)) * w], *out = &scratch[size_t(std::max(y - radius, 0)) * w];
            for (int x = 0; x < w; ++x) { d[x] = sum[x] * k; sum[x] += in[x] - out[x]; }
        }
    }
}

void Resize(const Plane& from, Plane& to) {
    for (uint32_t y = 0; y < to.h; ++y)
        for (uint32_t x = 0; x < to.w; ++x) to(x, y) = from.Sample((x + 0.5f) * from.w / to.w - 0.5f, (y + 0.5f) * from.h / to.h - 0.5f);
}

void Grow(Plane& p, int radius) {
    std::vector<float> line(std::max(p.w, p.h));
    const auto run = [&](float* first, uint32_t n, size_t step) {
        for (uint32_t i = 0; i < n; ++i) line[i] = first[i * step];
        for (uint32_t i = 0; i < n; ++i) {
            float m = 0;
            for (int j = std::max(0, int(i) - radius), e = std::min(int(n) - 1, int(i) + radius); j <= e; ++j) m = std::max(m, line[j]);
            first[i * step] = m;
        }
    };
    for (uint32_t y = 0; y < p.h; ++y) run(&p.at[size_t{y} * p.w], p.w, 1);
    for (uint32_t x = 0; x < p.w; ++x) run(&p.at[x], p.h, p.w);
}

void Enlarger::Set(uint32_t fw, uint32_t fh, uint32_t tw, uint32_t th) {
    if (fw == fw_ && fh == fh_ && tw == tw_ && th == th_) return;
    fw_ = fw; fh_ = fh; tw_ = tw; th_ = th;
    x_.resize(tw);
    f_.resize(tw);
    for (uint32_t x = 0; x < tw; ++x) {
        const float at = std::clamp((x + 0.5f) * fw / tw - 0.5f, 0.0f, fw - 1.001f);
        x_[x] = uint32_t(at);
        f_[x] = uint16_t((at - x_[x]) * 16);
    }
}

void Enlarger::Row(const uint8_t* from, uint32_t y, int channels, uint16_t* out, std::vector<uint16_t>& scratch) const {
    const float at = std::clamp((y + 0.5f) * fh_ / th_ - 0.5f, 0.0f, fh_ - 1.001f);
    const uint32_t iy = uint32_t(at), n = fw_ * channels;
    const uint16_t f = uint16_t((at - iy) * 8);
    const uint8_t *a = from + size_t{iy} * n, *b = a + n;
    scratch.resize(n + channels);
    uint16_t* s = scratch.data();
    for (uint32_t i = 0; i < n; ++i) s[i] = uint16_t(a[i] * (8 - f) + b[i] * f);  // at most 2040
    if (channels == 1) {
        for (uint32_t x = 0; x < tw_; ++x) out[x] = uint16_t(s[x_[x]] * (16 - f_[x]) + s[x_[x] + 1] * f_[x]);
    } else {
        for (uint32_t x = 0; x < tw_; ++x)
            for (int c = 0; c < channels; ++c) out[x * channels + c] = uint16_t(s[x_[x] * channels + c] * (16 - f_[x]) + s[(x_[x] + 1) * channels + c] * f_[x]);
    }
}

}  // namespace molecam
