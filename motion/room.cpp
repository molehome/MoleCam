#include "room.h"

#include <cmath>
#include <numeric>

namespace wcm {
namespace {

// A small shift, turn and change of size about a point.
struct Nudge {
    float dx = 0, dy = 0, turn = 0, size = 1;
    Point pivot;
    Point operator()(float x, float y) const {
        const float c = std::cos(turn) * size, s = std::sin(turn) * size, u = x - pivot.x, v = y - pivot.y;
        return {pivot.x + u * c - v * s + dx, pivot.y + u * s + v * c + dy};
    }
};

struct Spot { uint16_t x, y; float weight, want; };

// How badly the photo, nudged, disagrees with what is seen at the spots. Big errors are capped: something may be in the way.
float Cost(const std::vector<Spot>& spots, const Plane& photo, const Nudge& n) {
    float sum = 0, total = 0;
    for (const Spot& s : spots) {
        const Point p = n(s.x, s.y);
        if (p.x < 0 || p.y < 0 || p.x > photo.w - 1.0f || p.y > photo.h - 1.0f) { sum += s.weight * 12; total += s.weight; continue; }
        sum += s.weight * std::min(std::abs(photo.Sample(p.x, p.y) - s.want), 24.0f);
        total += s.weight;
    }
    return total > 0 ? sum / total : 1e9f;
}

std::vector<Spot> Spots(const Plane& want, const Plane& weight, size_t most) {
    std::vector<Spot> all;
    size_t n = 0;
    for (float w : weight.at) n += w > 0.05f;
    const uint32_t step = std::max<uint32_t>(1, uint32_t(std::sqrt(double(n) / double(most)) + 0.999));
    for (uint32_t y = step / 2; y < want.h; y += step)
        for (uint32_t x = step / 2; x < want.w; x += step)
            if (weight(x, y) > 0.05f) all.push_back({uint16_t(x), uint16_t(y), weight(x, y), want(x, y)});
    return all;
}

// Starts wide and closes in.
Nudge Search(const std::vector<Spot>& spots, const Plane& photo, Point pivot, float reach, bool turning, float& cost) {
    Nudge best;
    best.pivot = pivot;
    cost = Cost(spots, photo, best);
    // Anything other than "it has not moved" has to earn its place.
    const float still = cost;
    const auto consider = [&](const Nudge& n) { const float c = Cost(spots, photo, n); if (c < cost) { cost = c; best = n; } };
    const float step = std::max(2.0f, reach / 6);
    const std::vector<float> turns = turning ? std::vector<float>{-0.08f, -0.04f, 0, 0.04f, 0.08f} : std::vector<float>{0};
    for (float t : turns)
        for (float y = -reach / 2; y <= reach / 2; y += step)
            for (float x = -reach; x <= reach; x += step) consider({x, y, t, 1, pivot});
    float move = step / 2, turn = turning ? 0.02f : 0, size = turning ? 0.03f : 0;
    for (int round = 0; round < 5; ++round, move /= 2, turn /= 2, size /= 2) {
        for (bool better = true; better;) {
            const float before = cost;
            const Nudge at = best;
            for (float d : {-1.0f, 1.0f}) {
                Nudge n = at; n.dx += d * move; consider(n);
                n = at; n.dy += d * move; consider(n);
                if (turning) { n = at; n.turn += d * turn; consider(n); n = at; n.size += d * size; consider(n); }
            }
            better = cost < before - 0.01f;
        }
    }
    if (cost > still * 0.93f) { best = {}; best.pivot = pivot; cost = still; }
    return best;
}

uint8_t Byte(float v) { return uint8_t(std::clamp(v, 0.0f, 255.0f) + 0.5f); }

float SampleBytes(const uint8_t* p, uint32_t w, uint32_t h, int channels, float x, float y) {
    x = std::clamp(x, 0.0f, w - 1.001f);
    y = std::clamp(y, 0.0f, h - 1.001f);
    const uint32_t ix = uint32_t(x), iy = uint32_t(y);
    const float fx = x - ix, fy = y - iy;
    const uint8_t *a = p + (size_t{iy} * w + ix) * channels, *b = a + size_t{w} * channels;
    return (a[0] * (1 - fx) + a[channels] * fx) * (1 - fy) + (b[0] * (1 - fx) + b[channels] * fx) * fy;
}

}  // namespace

void Room::Prepare(const Pyramid& p, Plane& luma, Plane& detail) {
    const auto& l = p.At(2);
    luma.Size(l.w, l.h);
    for (size_t i = 0; i < luma.at.size(); ++i) luma.at[i] = l.y[i];
    // Compare detail, not brightness: the room gets lighter or darker, but its edges stay put.
    std::vector<float> scratch;
    Plane mean = luma;
    BoxBlur(mean, int(l.h / 18), 2, scratch);
    detail.Size(l.w, l.h);
    for (size_t i = 0; i < luma.at.size(); ++i) detail.at[i] = luma.at[i] - mean.at[i];
    BoxBlur(detail, 1, 1, scratch);
}

void Room::Add(const Frame& photo) {
    Photo p;
    p.full = photo;
    Pyramid small;
    small.Build(p.full);
    Prepare(small, p.luma, p.detail);
    std::erase_if(photos_, [&](const Photo& o) { return o.full.width != photo.width || o.full.height != photo.height; });
    size_t like = 0;
    float least = 1e9f;
    for (size_t i = 0; i < photos_.size(); ++i) {
        // The biggest local difference, so that a turned chair counts even though most of the room is the same.
        Plane d = p.detail;
        for (size_t k = 0; k < d.at.size(); ++k) d.at[k] = std::abs(d.at[k] - photos_[i].detail.at[k]);
        std::vector<float> scratch;
        BoxBlur(d, int(d.h / 20), 1, scratch);
        const float most = *std::max_element(d.at.begin(), d.at.end());
        if (most < least) { least = most; like = i; }
    }
    if (!photos_.empty() && (least < 5 || photos_.size() >= kMost)) photos_[like] = std::move(p);
    else photos_.push_back(std::move(p));
}

Room::Fit Room::Fill(const Frame& now, const Pyramid& small, const Outline& person, Crew& crew, Frame& out, int& used) const {
    if (photos_.empty()) return Fit::NoPhoto;
    if (photos_[0].full.width != now.width || photos_[0].full.height != now.height) return Fit::WrongSize;
    Plane luma, detail;
    Prepare(small, luma, detail);
    const uint32_t w = luma.w, h = luma.h;
    std::vector<float> scratch;

    // What to replace: the person with a good margin, for shadows and soft edges.
    Plane hole = person.at;
    for (float& v : hole.at) v = v > 0.15f ? 1.0f : 0.0f;
    Grow(hole, std::max(3, int(h / 36)));
    // The rest of the room shows whether the camera has moved. Close by the person is where a chair would be.
    Plane open = hole, near_ = hole;
    for (float& v : open.at) v = 1 - v;
    BoxBlur(near_, int(h / 9), 2, scratch);
    for (size_t i = 0; i < near_.at.size(); ++i) near_.at[i] *= open.at[i];
    // Ignore the very edge, where a nudged photo has nothing to compare.
    Point pivot{w / 2.0f, h / 2.0f};
    {
        double sx = 0, sy = 0, n = 0;
        for (uint32_t y = 0; y < h; ++y) for (uint32_t x = 0; x < w; ++x) if (hole(x, y) > 0) { sx += x; sy += y; ++n; }
        if (n > 0) pivot = {float(sx / n), float(sy / n)};
        if (n > 0.85 * w * h) return Fit::Moved;  // too close to the camera to see any room
    }
    const auto far_spots = Spots(detail, open, 2500), near_spots = Spots(detail, near_, 2500);
    if (far_spots.size() < 100) return Fit::Moved;

    // The whole camera first. Every photo was taken from the same place, so the steadiest answer wins.
    struct Try { Nudge camera, chair; float camera_cost, chair_cost, near_cost; };
    std::vector<Try> tries(photos_.size());
    crew.Rows(uint32_t(photos_.size()), [&](uint32_t a, uint32_t b) {
        for (uint32_t i = a; i < b; ++i) {
            Try& t = tries[i];
            t.camera = Search(far_spots, photos_[i].detail, {w / 2.0f, h / 2.0f}, h / 14.0f, false, t.camera_cost);
            t.near_cost = Cost(near_spots, photos_[i].detail, t.camera);
            t.chair = Search(near_spots, photos_[i].detail, pivot, h / 7.0f, true, t.chair_cost);
            if (t.chair_cost > t.near_cost * 0.93f) { t.chair = t.camera; t.chair_cost = t.near_cost; }
        }
    });
    size_t best = 0;
    for (size_t i = 1; i < tries.size(); ++i) if (std::min(tries[i].chair_cost, tries[i].near_cost) < std::min(tries[best].chair_cost, tries[best].near_cost)) best = i;
    const Try& t = tries[best];
    const Photo& photo = photos_[best];
    // Compare with how much detail there is to get wrong: a blank wall matches anything.
    float texture = 0;
    for (const Spot& s : far_spots) texture += std::min(std::abs(s.want), 24.0f);
    texture /= far_spots.size();
    if (t.camera_cost > 2.5f && t.camera_cost > 0.75f * texture) return Fit::Moved;
    used = int(best);

    // Where the chair's nudge explains what is seen better than the camera's, lean towards it, and carry that into the hole.
    Plane choice, weight, ratio, blue, red;
    choice.Size(w, h); weight.Size(w, h); ratio.Size(w, h);
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            const Point c = t.camera(float(x), float(y)), n = t.chair(float(x), float(y));
            const float see = detail(x, y), ec = std::min(std::abs(photo.detail.Sample(c.x, c.y) - see), 20.0f), en = std::min(std::abs(photo.detail.Sample(n.x, n.y) - see), 20.0f);
            choice(x, y) = (ec - en) * open(x, y);
            weight(x, y) = open(x, y);
        }
    BoxBlur(choice, int(h / 14), 2, scratch);
    BoxBlur(weight, int(h / 14), 2, scratch);
    for (size_t i = 0; i < choice.at.size(); ++i) choice.at[i] = std::clamp(0.5f + 1.2f * choice.at[i] / (weight.at[i] + 0.02f), 0.0f, 1.0f);
    const auto place = [&](float x, float y) {  // in quarter-size points
        const Point c = t.camera(x, y), n = t.chair(x, y);
        const float k = choice.Sample(x, y);
        return c + (n - c) * k;
    };

    // Match the light, smoothly, from what is seen around the hole.
    const auto spread = [&](Plane& value) {  // fills the hole from its surroundings, near ones counting most
        Plane sum = value, near_weight = open;
        for (size_t i = 0; i < sum.at.size(); ++i) sum.at[i] *= open.at[i];
        BoxBlur(sum, int(h / 10), 3, scratch);
        BoxBlur(near_weight, int(h / 10), 3, scratch);
        double all = 0, n = 0;
        for (size_t i = 0; i < value.at.size(); ++i) { all += value.at[i] * open.at[i]; n += open.at[i]; }
        const float mean = n > 0 ? float(all / n) : 0;
        for (size_t i = 0; i < value.at.size(); ++i) value.at[i] = (sum.at[i] + mean * 0.02f) / (near_weight.at[i] + 0.02f);
    };
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            const Point p = place(float(x), float(y));
            ratio(x, y) = std::clamp((luma(x, y) + 8) / (photo.luma.Sample(p.x, p.y) + 8), 0.5f, 2.0f);
        }
    spread(ratio);
    Pyramid was;
    was.Build(photo.full);
    const auto &ca = small.At(2), &cb = was.At(2);
    blue.Size(w, h); red.Size(w, h);
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            const size_t i = (size_t{std::min(y / 2, ca.ch - 1)} * ca.cw + std::min(x / 2, ca.cw - 1)) * 2;
            blue(x, y) = float(ca.uv[i]) - cb.uv[i];
            red(x, y) = float(ca.uv[i + 1]) - cb.uv[i + 1];
        }
    spread(blue); spread(red);

    // The picture itself: what is seen now everywhere it can be, and the photo in the hole.
    Plane soft = hole;
    BoxBlur(soft, std::max(1, int(h / 90)), 2, scratch);
    for (size_t i = 0; i < soft.at.size(); ++i) soft.at[i] = std::clamp(soft.at[i] * 2, 0.0f, 1.0f);  // all of the hole, fading outside it
    out = now;
    const uint32_t W = now.width, H = now.height;
    const float kx = float(w) / W, ky = float(h) / H;
    const uint8_t* from = photo.full.nv12.data();
    crew.Rows(H / 2, [&](uint32_t a, uint32_t b) {
        for (uint32_t y = a * 2; y < b * 2; ++y) {
            uint8_t* row = &out.nv12[size_t{y} * W];
            for (uint32_t x = 0; x < W; ++x) {
                const float qx = (x + 0.5f) * kx - 0.5f, qy = (y + 0.5f) * ky - 0.5f, k = soft.Sample(qx, qy);
                if (k <= 0) continue;
                const Point p = place(qx, qy);
                const float v = (SampleBytes(from, W, H, 1, (p.x + 0.5f) / kx - 0.5f, (p.y + 0.5f) / ky - 0.5f) + 8) * ratio.Sample(qx, qy) - 8;
                row[x] = Byte(row[x] + (v - row[x]) * k);
            }
        }
        for (uint32_t y = a; y < b; ++y) {
            uint8_t* row = &out.nv12[size_t{W} * H + size_t{y} * W];
            const uint8_t* c = from + size_t{W} * H;
            for (uint32_t x = 0; x < W / 2; ++x) {
                const float qx = (2 * x + 1.0f) * kx - 0.5f, qy = (2 * y + 1.0f) * ky - 0.5f, k = soft.Sample(qx, qy);
                if (k <= 0) continue;
                const Point p = place(qx, qy);
                const float px = (p.x + 0.5f) / kx / 2 - 0.5f, py = (p.y + 0.5f) / ky / 2 - 0.5f;
                const float u = SampleBytes(c, W / 2, H / 2, 2, px, py) + blue.Sample(qx, qy), v = SampleBytes(c + 1, W / 2, H / 2, 2, px, py) + red.Sample(qx, qy);
                row[2 * x] = Byte(row[2 * x] + (u - row[2 * x]) * k);
                row[2 * x + 1] = Byte(row[2 * x + 1] + (v - row[2 * x + 1]) * k);
            }
        }
    });
    return Fit::Good;
}

Scanner::Step Scanner::Update(const Frame& frame, const Pyramid& small, float person, double now, Frame& photo) {
    if (!on_) return Step::Off;
    if (now - began_ > 180) { on_ = false; return Step::GaveUp; }
    const auto& l = small.At(3);
    const size_t n = size_t{l.w} * l.h;
    // Stillness, by the most changed of many small patches: someone may still be at the edge.
    bool still = last_.size() == n;
    if (still) {
        for (uint32_t y = 0; y + 8 <= l.h && still; y += 8)
            for (uint32_t x = 0; x + 8 <= l.w; x += 8) {
                int d = 0;
                for (uint32_t j = 0; j < 8; ++j) for (uint32_t i = 0; i < 8; ++i) d += std::abs(int(l.y[(y + j) * l.w + x + i]) - last_[(y + j) * l.w + x + i]);
                if (d > 64 * 9) { still = false; break; }
            }
    }
    last_.assign(l.y, l.y + n);
    if (person > 0.02f) armed_ = true;  // back in view: ready for the next one
    if (person > 0.003f || !still || !armed_) {
        empty_ = 0;
        summed_ = 0;
        return person > 0.003f || !armed_ ? Step::WaitingToLeave : Step::WaitingForStill;
    }
    if (empty_ == 0) empty_ = now;
    if (now - empty_ < 1.5) return Step::WaitingForStill;  // time for the webcam's own brightness to settle
    if (summed_ == 0) sum_.assign(frame.nv12.size(), 0);
    if (sum_.size() != frame.nv12.size()) { summed_ = 0; return Step::WaitingForStill; }
    for (size_t i = 0; i < sum_.size(); ++i) sum_[i] += frame.nv12[i];
    if (++summed_ < 8) return Step::WaitingForStill;
    photo.width = frame.width; photo.height = frame.height;
    photo.nv12.resize(sum_.size());
    for (size_t i = 0; i < sum_.size(); ++i) photo.nv12[i] = uint8_t((sum_[i] + 4) >> 3);
    summed_ = 0;
    empty_ = 0;
    armed_ = false;
    began_ = now;
    return Step::Taken;
}

}  // namespace wcm
