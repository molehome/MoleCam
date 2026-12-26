#include "room.h"

#include <algorithm>
#include <atomic>
#include <cmath>

namespace molecam {
namespace {

constexpr uint32_t kPaintW = RoomPainter::kWidth, kPaintH = RoomPainter::kHeight;
uint8_t Luma(float v) { return uint8_t(std::clamp(v, 16.0f, 235.0f) + 0.5f); }
uint8_t Chroma(float v) { return uint8_t(std::clamp(v, 16.0f, 240.0f) + 0.5f); }

}  // namespace

// One painting, on its own thread, since it takes seconds.
struct Room::Job {
    RoomPainter painter;
    std::vector<float> picture, hole, filled;
    std::thread thread;
    std::atomic<bool> done{false};
    bool ok = false;
    explicit Job(const std::wstring& folder) : painter(folder) {}
    ~Job() { painter.Stop(); if (thread.joinable()) thread.join(); }
};

Room::Room(const std::wstring& models, bool in_step) : folder_(models), in_step_(in_step) {}
Room::~Room() = default;

void Room::Forget() {
    job_.reset();
    now_ = {};
    luma_ = blue_ = red_ = held_ = {};
    known_.clear(); last_.clear();
    ready_ = false;
}

void Room::Start(uint32_t w, uint32_t h) {
    Forget();
    now_.width = w; now_.height = h;
    now_.nv12.assign(Nv12Size(w, h), 128);
    luma_.Size(w / 4, h / 4);
    blue_.Size(w / 8, h / 8); red_.Size(w / 8, h / 8);
    std::fill(luma_.at.begin(), luma_.at.end(), 0.0f);
    std::fill(blue_.at.begin(), blue_.at.end(), 128.0f);
    std::fill(red_.at.begin(), red_.at.end(), 128.0f);
    const size_t n = luma_.at.size();
    known_.assign(n, 0); was_.assign(n, 0); still_.assign(n, 0); age_.assign(n, 0);
    samples_ = since_paint_ = moved_ = 0;
    hidden_ = painted_ = 0;
}

// The light changes, and the webcam makes its own adjustments. What can be seen of the room shows by how much, and that is
// carried smoothly into what cannot.
void Room::FindLight(const Pyramid& shrunk, const Plane& cover) {
    const auto &l = shrunk.At(3), &c = shrunk.At(2);
    const uint32_t w = blue_.w, h = blue_.h;
    Plane weight;
    for (Plane* p : {&light_, &light_u_, &light_v_, &weight}) p->Size(w, h);
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            const size_t q = size_t{y} * 2 * luma_.w + x * 2, r = q + luma_.w;
            const bool see = known_[q] && known_[q + 1] && known_[r] && known_[r + 1] && cover.at[q] + cover.at[q + 1] + cover.at[r] + cover.at[r + 1] <= 0;
            const uint8_t* uv = c.uv + (size_t{y} * c.cw + x) * 2;
            const float k = see ? 1.0f : 0.0f;
            weight(x, y) = k;
            light_(x, y) = k * std::clamp(l.y[size_t{y} * l.w + x] - (luma_.at[q] + luma_.at[q + 1] + luma_.at[r] + luma_.at[r + 1]) / 4, -70.0f, 70.0f);
            light_u_(x, y) = k * std::clamp(uv[0] - blue_(x, y), -30.0f, 30.0f);
            light_v_(x, y) = k * std::clamp(uv[1] - red_(x, y), -30.0f, 30.0f);
        }
    double all = 0;
    for (float v : weight.at) all += v;
    const auto spread = [&](Plane& p) {  // near ones count most, but there is always an answer
        double sum = 0;
        for (float v : p.at) sum += v;
        const float mean = all > 0 ? float(sum / all) : 0;
        Plane far_ = p;
        BoxBlur(p, std::max(1, int(h / 16)), 2, scratch_);
        BoxBlur(far_, std::max(2, int(h / 5)), 2, scratch_);
        for (size_t i = 0; i < p.at.size(); ++i) p.at[i] += far_.at[i] * 0.03f + mean * 0.0005f;
    };
    spread(light_); spread(light_u_); spread(light_v_);
    Plane far_ = weight;
    BoxBlur(weight, std::max(1, int(h / 16)), 2, scratch_);
    BoxBlur(far_, std::max(2, int(h / 5)), 2, scratch_);
    for (size_t i = 0; i < weight.at.size(); ++i) {
        const float k = 1 / (weight.at[i] + far_.at[i] * 0.03f + 0.0005f);
        light_.at[i] *= k; light_u_.at[i] *= k; light_v_.at[i] *= k;
    }
}

float Room::Off(const Pyramid& shrunk, uint32_t x, uint32_t y) const {
    const auto& l = shrunk.At(2);
    const uint32_t ex = std::min(x / 2, blue_.w - 1), ey = std::min(y / 2, blue_.h - 1);
    const uint8_t* uv = l.uv + (size_t{ey} * l.cw + ex) * 2;
    const float a = std::abs(l.y[size_t{y} * l.w + x] - luma_(x, y) - light_(ex, ey));
    const float b = std::abs(uv[0] - blue_(ex, ey) - light_u_(ex, ey)) + std::abs(uv[1] - red_(ex, ey) - light_v_(ex, ey));
    return std::max(a, b * 1.6f);
}

// Remembers one cell, in the light of when the room was first seen.
void Room::Write(const Frame& frame, uint32_t x, uint32_t y) {
    const uint32_t W = frame.width, H = frame.height, w = luma_.w, h = luma_.h;
    const uint32_t x0 = x * 4, y0 = y * 4, x1 = x + 1 == w ? W : x0 + 4, y1 = y + 1 == h ? H : y0 + 4;
    const uint32_t ex = std::min(x / 2, blue_.w - 1), ey = std::min(y / 2, blue_.h - 1);
    const float dy = light_(ex, ey), du = light_u_(ex, ey), dv = light_v_(ex, ey);
    float sum = 0;
    for (uint32_t j = y0; j < y1; ++j)
        for (uint32_t i = x0; i < x1; ++i) { const uint8_t v = Luma(frame.nv12[size_t{j} * W + i] - dy); now_.nv12[size_t{j} * W + i] = v; sum += v; }
    luma_(x, y) = sum / float((x1 - x0) * (y1 - y0));
    const size_t base = size_t{W} * H;
    float u = 0, v = 0;
    int n = 0;
    for (uint32_t j = y0 / 2; j < (y1 + 1) / 2; ++j)
        for (uint32_t i = x0 / 2; i < (x1 + 1) / 2; ++i, ++n) {
            const size_t at = base + size_t{j} * W + i * 2;
            u += now_.nv12[at] = Chroma(frame.nv12[at] - du);
            v += now_.nv12[at + 1] = Chroma(frame.nv12[at + 1] - dv);
        }
    blue_(ex, ey) = u / n; red_(ex, ey) = v / n;
    known_[size_t{y} * w + x] = 1;
}

void Room::Learn(const Frame& frame, const Pyramid& shrunk, const Plane& person) {
    if (broken_) return;
    const auto& l = shrunk.At(2);
    if (person.w != l.w || person.h != l.h) return;
    if (now_.width != frame.width || now_.height != frame.height || known_.empty()) Start(frame.width, frame.height);
    Take();
    held_ = {};
    const uint32_t w = l.w, h = l.h;
    const size_t n = size_t{w} * h;
    Plane cover = person;
    for (float& v : cover.at) v = v > 0 ? 1.0f : 0.0f;
    Grow(cover, std::max(2, int(h / 20)));
    FindLight(shrunk, cover);

    const bool first = last_.size() != n;
    if (first) last_.assign(l.y, l.y + n);
    size_t seen = 0, wrong = 0;
    std::vector<std::pair<uint32_t, uint32_t>> changed;
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            const size_t i = size_t{y} * w + x;
            const bool same = std::abs(int(l.y[i]) - last_[i]) < 7;
            last_[i] = l.y[i];
            if (cover.at[i] > 0) { was_[i] = 1; still_[i] = 0; continue; }
            still_[i] = same ? uint8_t(std::min(still_[i] + 1, 250)) : 0;
            age_[i] = uint8_t(std::min(age_[i] + 1, 250));
            if (known_[i]) {
                const bool off = Off(shrunk, x, y) > 22;
                ++seen; wrong += off;
                if (off && still_[i] >= 14) changed.emplace_back(x, y);  // something was moved
            } else if (still_[i] >= (was_[i] ? 9 : 4) || (!was_[i] && age_[i] >= 20)) {
                // Somewhere the person has been has to hold still for longer: it might be them, missed for a moment.
                Write(frame, x, y);
            }
        }
    // With their surroundings, or what was moved would have a ragged edge.
    for (const auto& [x, y] : changed)
        for (uint32_t j = y > 3 ? y - 3 : 0; j <= std::min(h - 1, y + 3); ++j)
            for (uint32_t i = x > 3 ? x - 3 : 0; i <= std::min(w - 1, x + 3); ++i)
                if (uint8_t& s = still_[size_t{j} * w + i]; s >= 5) { Write(frame, i, j); s = 5; }  // once is enough
    // Most of the room does not match: the laptop was moved, or it is another room.
    moved_ = seen > n / 10 && wrong > seen * 35 / 100 ? moved_ + 1 : 0;
    if (moved_ >= 3) { Start(frame.width, frame.height); return; }

    ++samples_; ++since_paint_;
    hidden_ = 0;
    for (size_t i = 0; i < n; ++i) hidden_ += !known_[i];
    if (job_ || samples_ < 12 || hidden_ > n * 85 / 100) return;
    if (!ready_ || (hidden_ < painted_ * 8 / 10 && since_paint_ > 100)) Paint();
}

void Room::Paint() {
    since_paint_ = 0;
    painted_ = hidden_;
    if (hidden_ == 0) { ready_ = true; return; }
    try {
        job_ = std::make_unique<Job>(folder_);
    } catch (const std::exception&) { broken_ = true; return; }
    Job& j = *job_;
    j.picture.resize(size_t{kPaintW} * kPaintH * 3);
    j.hole.resize(size_t{kPaintW} * kPaintH);
    Pyramid shrunk;
    shrunk.Build(now_);
    const auto& p = shrunk.At(now_.width > 1024 ? 1 : 0);
    const size_t n = j.hole.size();
    for (uint32_t y = 0; y < kPaintH; ++y)
        for (uint32_t x = 0; x < kPaintW; ++x) {
            const float fx = std::clamp((x + 0.5f) * p.w / kPaintW - 0.5f, 0.0f, p.w - 1.001f), fy = std::clamp((y + 0.5f) * p.h / kPaintH - 0.5f, 0.0f, p.h - 1.001f);
            const uint32_t ix = uint32_t(fx), iy = uint32_t(fy);
            const float ax = fx - ix, ay = fy - iy;
            const uint8_t* a = p.y + size_t{iy} * p.w + ix;
            const float Y = (((a[0] * (1 - ax) + a[1] * ax) * (1 - ay) + (a[p.w] * (1 - ax) + a[p.w + 1] * ax) * ay) - 16) * 1.1644f;
            const uint8_t* c = p.uv + (size_t{std::min(iy / 2, p.ch - 1)} * p.cw + std::min(ix / 2, p.cw - 1)) * 2;
            const float u = float(c[0]) - 128, v = float(c[1]) - 128;
            const size_t i = size_t{y} * kPaintW + x;
            j.picture[i] = std::clamp(Y + 1.7927f * v, 0.0f, 255.0f) / 255;
            j.picture[n + i] = std::clamp(Y - 0.2132f * u - 0.5329f * v, 0.0f, 255.0f) / 255;
            j.picture[2 * n + i] = std::clamp(Y + 2.1124f * u, 0.0f, 255.0f) / 255;
        }
    std::fill(j.hole.begin(), j.hole.end(), 0.0f);
    const uint32_t w = luma_.w, h = luma_.h;
    for (uint32_t y = 0; y < kPaintH; ++y)  // any part of a cell that is not known
        for (uint32_t x = 0; x < kPaintW; ++x)
            for (uint32_t cy = y * h / kPaintH; cy <= std::min(h - 1, ((y + 1) * h - 1) / kPaintH); ++cy)
                for (uint32_t cx = x * w / kPaintW; cx <= std::min(w - 1, ((x + 1) * w - 1) / kPaintW); ++cx)
                    if (!known_[size_t{cy} * w + cx]) j.hole[size_t{y} * kPaintW + x] = 1;
    const auto work = [&j] { j.ok = j.painter.Paint(j.picture, j.hole, j.filled); j.done = true; };
    if (in_step_) { work(); Take(); } else j.thread = std::thread(work);
}

// Puts a finished painting where the room has never been seen.
void Room::Take() {
    if (!job_ || !job_->done) return;
    if (job_->thread.joinable()) job_->thread.join();
    const auto job = std::move(job_);
    if (!job->ok) { broken_ = true; ready_ = false; return; }
    const uint32_t W = now_.width, H = now_.height, w = luma_.w, h = luma_.h;
    Plane soft;
    soft.Size(w, h);
    for (size_t i = 0; i < soft.at.size(); ++i) soft.at[i] = known_[i] ? 0.0f : 1.0f;
    const Plane hole = soft;
    BoxBlur(soft, std::max(1, int(h / 90)), 1, scratch_);
    for (size_t i = 0; i < soft.at.size(); ++i) soft.at[i] = std::max(hole.at[i], soft.at[i]);  // all of the hole, fading outside it
    Plane c[3];
    const size_t n = size_t{kPaintW} * kPaintH;
    for (int k = 0; k < 3; ++k) c[k].Size(kPaintW, kPaintH);
    for (size_t i = 0; i < n; ++i) {
        const float r = job->filled[i] * 255, g = job->filled[n + i] * 255, b = job->filled[2 * n + i] * 255;
        c[0].at[i] = 16 + 0.1826f * r + 0.6142f * g + 0.0620f * b;
        c[1].at[i] = 128 - 0.1006f * r - 0.3386f * g + 0.4392f * b;
        c[2].at[i] = 128 + 0.4392f * r - 0.3989f * g - 0.0403f * b;
    }
    for (int k : {1, 2}) BoxBlur(c[k], 4, 2, scratch_);  // it is given to faint streaks of colour
    const auto at = [&](const Plane& p, float x, float y) { return p.Sample(x * kPaintW / W - 0.5f, y * kPaintH / H - 0.5f); };
    for (uint32_t y = 0; y < H; ++y)
        for (uint32_t x = 0; x < W; ++x) {
            const float k = soft.Sample((x + 0.5f) * w / W - 0.5f, (y + 0.5f) * h / H - 0.5f);
            if (k <= 0) continue;
            uint8_t& v = now_.nv12[size_t{y} * W + x];
            v = Luma(v + (at(c[0], x + 0.5f, y + 0.5f) - v) * (known_[size_t{std::min(y / 4, h - 1)} * w + std::min(x / 4, w - 1)] ? k : 1));
            if ((x | y) & 1) continue;
            uint8_t* uv = &now_.nv12[size_t{W} * H + size_t{y / 2} * W + x];
            uv[0] = Chroma(uv[0] + (at(c[1], x + 1.0f, y + 1.0f) - uv[0]) * k);
            uv[1] = Chroma(uv[1] + (at(c[2], x + 1.0f, y + 1.0f) - uv[1]) * k);
        }
    Pyramid shrunk;
    shrunk.Build(now_);
    const auto& l = shrunk.At(2);
    for (size_t i = 0; i < luma_.at.size(); ++i) luma_.at[i] = l.y[i];
    for (uint32_t y = 0; y < blue_.h; ++y)
        for (uint32_t x = 0; x < blue_.w; ++x) { const uint8_t* uv = l.uv + (size_t{y} * l.cw + x) * 2; blue_(x, y) = uv[0]; red_(x, y) = uv[1]; }
    ready_ = true;
}

bool Room::Empty(const Frame& frame, const Pyramid& shrunk, const Plane& person, Crew& crew, Frame& out) {
    const auto& l = shrunk.At(2);
    const uint32_t W = frame.width, H = frame.height, w = l.w, h = l.h;
    if (!Ready(W, H) || person.w != w || person.h != h) return false;
    const size_t n = size_t{w} * h;
    Plane cover = person;
    for (float& v : cover.at) v = v > 0 ? 1.0f : 0.0f;
    Grow(cover, std::max(2, int(h / 28)));
    // Where the room has never been seen, it is always the painting, so that nobody shows if the outline is lost.
    for (size_t i = 0; i < n; ++i) if (!known_[i]) cover.at[i] = 1;
    const bool before = held_.at.size() == n;
    if (before) for (size_t i = 0; i < n; ++i) if (held_.at[i] > 0.5f) cover.at[i] = 1;

    // Light a moment ago is the better guide, since a hand that has not been noticed yet would pass for a change of light. Unless
    // that fits badly: then the light really has changed.
    Plane near_ = cover, odd;
    odd.Size(w, h);
    const auto compare = [&] {
        size_t seen = 0, wrong = 0;
        for (uint32_t y = 0; y < h; ++y)
            for (uint32_t x = 0; x < w; ++x) {
                const size_t i = size_t{y} * w + x;
                odd.at[i] = cover.at[i] > 0 ? 0 : std::min(Off(shrunk, x, y), 60.0f);
                if (cover.at[i] <= 0) { ++seen; wrong += odd.at[i] > 26; }
            }
        return seen < n / 20 ? 1.0f : float(wrong) / float(seen);
    };
    if (!before) FindLight(shrunk, cover);
    float bad = compare();
    if (bad > 0.15f && before) { FindLight(shrunk, cover); bad = compare(); }
    if (bad > 0.35f) return false;  // nothing to go by, or the laptop was moved

    // The outline misses quick hands. Near the person, whatever does not look like the room is them.
    BoxBlur(near_, int(h / 8), 2, scratch_);
    BoxBlur(odd, 1, 1, scratch_);
    for (size_t i = 0; i < n; ++i) odd.at[i] = odd.at[i] > 13 && near_.at[i] > 0.004f ? 1.0f : 0.0f;
    Grow(odd, std::max(2, int(h / 36)));
    if (!before) { held_.Size(w, h); std::fill(held_.at.begin(), held_.at.end(), 0.0f); }
    for (size_t i = 0; i < n; ++i) {
        const float fresh = std::max(odd.at[i], cover.at[i] > 0 && known_[i] && held_.at[i] <= 0.5f ? 1.0f : 0.0f);
        held_.at[i] = std::max(fresh, held_.at[i] - 0.17f);  // for a few pictures more
        cover.at[i] = std::max(cover.at[i], held_.at[i] > 0 ? 1.0f : 0.0f);
    }
    FindLight(shrunk, cover);
    Plane soft = cover;
    BoxBlur(soft, std::max(1, int(h / 80)), 2, scratch_);
    for (size_t i = 0; i < n; ++i) soft.at[i] = std::clamp(soft.at[i] * 2, 0.0f, 1.0f);  // all of what is covered, fading outside it

    out = frame;
    const uint8_t* room = now_.nv12.data();
    crew.Rows(H / 2, [&](uint32_t a, uint32_t b) {
        for (uint32_t pair = a; pair < b; ++pair) {
            for (uint32_t x = 0; x < W; x += 2) {
                const float k = soft.Sample((x + 1.0f) * w / W - 0.5f, (pair * 2 + 1.0f) * h / H - 0.5f);
                if (k <= 0) continue;
                const float lx = (x + 1.0f) * light_.w / W - 0.5f, ly = (pair * 2 + 1.0f) * light_.h / H - 0.5f;
                const float d = light_.Sample(lx, ly);
                for (uint32_t j = 0; j < 2; ++j)
                    for (uint32_t i = x; i < x + 2; ++i) {
                        const size_t at = size_t{pair * 2 + j} * W + i;
                        out.nv12[at] = Luma(frame.nv12[at] + (room[at] + d - frame.nv12[at]) * k);
                    }
                const size_t at = size_t{W} * H + size_t{pair} * W + x;
                out.nv12[at] = Chroma(frame.nv12[at] + (room[at] + light_u_.Sample(lx, ly) - frame.nv12[at]) * k);
                out.nv12[at + 1] = Chroma(frame.nv12[at + 1] + (room[at + 1] + light_v_.Sample(lx, ly) - frame.nv12[at + 1]) * k);
            }
        }
    });
    return true;
}

}  // namespace molecam
