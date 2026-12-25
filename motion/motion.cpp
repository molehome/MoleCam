#include "motion.h"

#include <chrono>
#include <cmath>
#include <cstring>
#include <utility>

namespace wcm {
namespace {

constexpr double kDissolve = 0.7, kFade = 0.25;
constexpr float kMaxZoom = 3;

float Ease(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3 - 2 * t); }

uint32_t Hash(uint32_t x, uint32_t y) {
    uint32_t h = x * 374761393u + y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

void ToBytes(const Plane& p, float scale, std::vector<uint8_t>& out) {
    out.resize(p.at.size());
    for (size_t i = 0; i < out.size(); ++i) out[i] = uint8_t(std::clamp(p.at[i] * scale, 0.0f, 255.0f) + 0.5f);
}

void Mix(Frame& to, const Frame& from, float amount) {  // towards `from`
    if (to.nv12.size() != from.nv12.size()) return;
    const int k = int(std::clamp(amount, 0.0f, 1.0f) * 256);
    uint8_t* a = to.nv12.data();
    const uint8_t* b = from.nv12.data();
    for (size_t i = 0, n = to.nv12.size(); i < n; ++i) a[i] = uint8_t((a[i] * (256 - k) + b[i] * k + 128) >> 8);
}

double Clock() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

}  // namespace

Motion::Motion(const std::wstring& models, unsigned helpers, bool in_step)
    : crew_(helpers), people_(models), hands_(models), faces_(models), in_step_(in_step) {
    if (!in_step_) tracker_ = std::thread([this] { Track(); });
}

Motion::~Motion() {
    { std::lock_guard hold(track_lock_); closing_ = true; }
    track_wake_.notify_all();
    if (tracker_.joinable()) tracker_.join();
}

// ---------------------------------------------------------------- Controls

void Motion::Use(const Settings& s) { std::lock_guard hold(lock_); settings_ = s; }
void Motion::ToggleVanish() { std::lock_guard hold(lock_); want_vanish_ = true; }
void Motion::ToggleFreeze() { std::lock_guard hold(lock_); want_freeze_ = true; }
void Motion::Reset() { std::lock_guard hold(lock_); want_reset_ = true; }
void Motion::ForgetRoom() { std::lock_guard hold(lock_); want_forget_ = true; }
void Motion::Scan(bool on) { std::lock_guard hold(lock_); want_scan_ = on; report_.scanning = on; }
Report Motion::Now() const { std::lock_guard hold(lock_); return report_; }
bool Motion::WantsWebcam() const { std::lock_guard hold(lock_); return report_.scanning; }

void Motion::Say(const std::string& note, bool beep) {
    std::lock_guard hold(lock_);
    report_.note = note;
    report_.beep = beep;
    ++report_.note_id;
}

// ---------------------------------------------------------------- Tracking

void Motion::Track() {
    Frame frame;
    for (;;) {
        double at;
        {
            std::unique_lock hold(track_lock_);
            track_wake_.wait(hold, [this] { return closing_ || track_ready_; });
            if (closing_) return;
            std::swap(frame, track_frame_);
            at = track_at_;
            track_ready_ = false;
        }
        Follow(frame, at);
    }
}

void Motion::Follow(const Frame& frame, double at) {
    const double began = Clock();
    Allowed allowed;
    { std::lock_guard hold(lock_); allowed = settings_.allowed; }
    Read read;
    try {
        track_small_.Build(frame);
        const auto hands = hands_.Find(track_small_, at);
        // The face matters only when there is a hand that might be touching it.
        const auto face = hands.empty() ? std::nullopt : faces_.Find(track_small_);
        read = reader_.Update(hands, face, at, allowed);
        for (Point* p : {&read.where, &read.zoom_from, &read.zoom_at}) { p->x /= frame.width; p->y /= frame.height; }
    } catch (const std::exception&) {
        Say("Gesture tracking had a problem and skipped a picture.");
    }
    {
        std::lock_guard hold(track_lock_);
        reads_.emplace_back(read, at);
    }
    std::lock_guard hold(lock_);
    report_.track_ms += (float(Clock() - began) * 1000 - report_.track_ms) * 0.1f;
}

void Motion::Act(const Read& r, double now) {
    if (r.zooming) {
        if (!zooming_) { zoom_base_ = zoom_; look_base_ = look_; }
        zoom_want_ = std::clamp(zoom_base_ * r.stretch, 1.0f, kMaxZoom);
        // Keep what was between the hands between the hands.
        const Point grabbed = look_base_ + (r.zoom_from - Point{0.5f, 0.5f}) * (zoom_base_ > 1.02f ? 0.3f : 1.0f);
        look_want_ = zoom_base_ > 1.02f ? look_base_ : grabbed;
    } else if (zooming_ && zoom_want_ < 1.15f) {
        zoom_want_ = 1;
    }
    zooming_ = r.zooming;
    switch (r.fired) {
        case Gesture::Vanish: want_vanish_ = true; break;
        case Gesture::Freeze: want_freeze_ = true; break;
        case Gesture::Confetti:
        case Gesture::Hearts:
            // Nobody should burst into confetti while they are supposed to be invisible.
            if (presence_ == Presence::Here && !frozen_) Burst(r.fired, r.where, now);
            break;
        default: break;
    }
}

// ---------------------------------------------------------------- The picture

void Motion::FindOutline(double) {
    if (outline_fresh_) return;
    outline_fresh_ = true;
    Plane before = std::move(outline_.at);
    try {
        people_.Find(small_, mask_);
    } catch (const std::exception&) {
        outline_ok_ = false;
        return;
    }
    const auto& l = small_.At(2);
    Plane coarse;
    coarse.Size(mask_.w, mask_.h);
    for (size_t i = 0; i < coarse.at.size(); ++i) coarse.at[i] = mask_.at[i] / 255.0f;
    Plane &p = outline_.at, guide, gp, gg;
    p.Size(l.w, l.h);
    Resize(coarse, p);
    // The model's outline is soft. Lean it on the edges in the picture (a "guided filter").
    const int r = std::max(2, int(l.h / 45));
    guide.Size(l.w, l.h); gp.Size(l.w, l.h); gg.Size(l.w, l.h);
    const size_t n = p.at.size();
    for (size_t i = 0; i < n; ++i) {
        guide.at[i] = l.y[i] / 255.0f;
        gp.at[i] = guide.at[i] * p.at[i];
        gg.at[i] = guide.at[i] * guide.at[i];
    }
    Plane mg = guide;
    BoxBlur(mg, r, 1, scratch_); BoxBlur(p, r, 1, scratch_); BoxBlur(gp, r, 1, scratch_); BoxBlur(gg, r, 1, scratch_);
    for (size_t i = 0; i < n; ++i) {
        const float a = (gp.at[i] - mg.at[i] * p.at[i]) / (gg.at[i] - mg.at[i] * mg.at[i] + 0.0008f);
        gp.at[i] = a;
        p.at[i] = p.at[i] - a * mg.at[i];
    }
    BoxBlur(gp, r, 1, scratch_); BoxBlur(p, r, 1, scratch_);
    const bool steady = before.at.size() == n;
    for (size_t i = 0; i < n; ++i) {
        float v = std::clamp((gp.at[i] * guide.at[i] + p.at[i] - 0.3f) * 2.5f, 0.0f, 1.0f);
        // Take the shimmer out of edges, without lagging behind real movement.
        if (steady) { const float d = std::abs(v - before.at[i]); v = before.at[i] + (v - before.at[i]) * std::min(1.0f, 0.45f + d); }
        p.at[i] = v;
    }
    outline_ok_ = true;
}

// Blurs everything but the person. `still` keeps whatever alpha is given, even all zero.
void Motion::Blur(Frame& frame, const Plane& alpha, bool) {
    static thread_local Pyramid own;
    own.Build(frame);
    const auto& l = own.At(2);
    const uint32_t w = l.w, h = l.h, cw = l.cw, ch = l.ch, W = frame.width, H = frame.height;
    const bool cut = alpha.w == w && alpha.h == h;
    Plane y, weight, u, v, small_weight;
    y.Size(w, h); weight.Size(w, h); u.Size(cw, ch); v.Size(cw, ch); small_weight.Size(cw, ch);
    // The person is left out of the blur, so that no glow of them spreads into the room.
    for (size_t i = 0; i < y.at.size(); ++i) {
        const float k = cut ? 1 - std::min(1.0f, alpha.at[i] * 1.5f) : 1;
        weight.at[i] = k * k + 0.002f;
        y.at[i] = l.y[i] * weight.at[i];
    }
    for (uint32_t j = 0; j < ch; ++j)
        for (uint32_t i = 0; i < cw; ++i) {
            const float k = weight(std::min(2 * i, w - 1), std::min(2 * j, h - 1));
            const uint8_t* c = l.uv + (size_t{j} * cw + i) * 2;
            small_weight(i, j) = k; u(i, j) = c[0] * k; v(i, j) = c[1] * k;
        }
    const int r = std::max(2, int(h / 24));
    std::vector<float> scratch[2];
    const std::function<void(uint32_t, uint32_t)> blur = [&](uint32_t a, uint32_t b) {
        std::vector<float> s;
        for (uint32_t i = a; i < b; ++i) {
            if (i == 0) BoxBlur(y, r, 3, s);
            if (i == 1) BoxBlur(weight, r, 3, s);
            if (i == 2) { BoxBlur(u, r / 2, 3, s); BoxBlur(v, r / 2, 3, s); BoxBlur(small_weight, r / 2, 3, s); }
        }
    };
    crew_.Rows(3, blur);
    static thread_local std::vector<uint8_t> by, buv, ba;
    for (size_t i = 0; i < y.at.size(); ++i) y.at[i] /= weight.at[i];
    ToBytes(y, 1, by);
    buv.resize(size_t{cw} * ch * 2);
    for (size_t i = 0; i < u.at.size(); ++i) {
        buv[2 * i] = uint8_t(std::clamp(u.at[i] / small_weight.at[i], 0.0f, 255.0f) + 0.5f);
        buv[2 * i + 1] = uint8_t(std::clamp(v.at[i] / small_weight.at[i], 0.0f, 255.0f) + 0.5f);
    }
    if (cut) ToBytes(alpha, 255, ba); else ba.assign(size_t{w} * h, 0);
    Enlarger full, chroma, chroma_alpha;
    full.Set(w, h, W, H);
    chroma.Set(cw, ch, W / 2, H / 2);
    chroma_alpha.Set(w, h, W / 2, H / 2);
    const uint8_t *pby = by.data(), *pbuv = buv.data(), *pba = ba.data();
    crew_.Rows(H / 2, [&](uint32_t a, uint32_t b) {
        std::vector<uint16_t> back(W + 2), keep(W + 2), s;
        for (uint32_t row = a * 2; row < b * 2; ++row) {
            full.Row(pby, row, 1, back.data(), s);
            full.Row(pba, row, 1, keep.data(), s);
            uint8_t* d = &frame.nv12[size_t{row} * W];
            for (uint32_t x = 0; x < W; ++x) {
                const uint32_t k = (keep[x] + 64u) >> 7;
                d[x] = uint8_t((d[x] * k + ((back[x] + 64u) >> 7) * (255 - k) + 128) * 257 >> 16);
            }
        }
        for (uint32_t row = a; row < b; ++row) {
            chroma.Row(pbuv, row, 2, back.data(), s);
            chroma_alpha.Row(pba, row, 1, keep.data(), s);
            uint8_t* d = &frame.nv12[size_t{W} * H + size_t{row} * W];
            for (uint32_t x = 0; x < W / 2; ++x) {
                const uint32_t k = (keep[x] + 64u) >> 7;
                for (int c = 0; c < 2; ++c) d[2 * x + c] = uint8_t((d[2 * x + c] * k + ((back[2 * x + c] + 64u) >> 7) * (255 - k) + 128) * 257 >> 16);
            }
        }
    });
}

// Breaks the live picture up into squares, from the top down, with the empty room behind it.
void Motion::Dissolve(Frame& frame, float gone) {
    const uint32_t W = frame.width, H = frame.height, cell = std::max(4u, H / 90) & ~1u;
    static thread_local std::vector<uint8_t> alpha;
    ToBytes(outline_.at, 255, alpha);
    const uint32_t qw = outline_.at.w, qh = outline_.at.h;
    const bool lit = outline_ok_ && !alpha.empty();
    const float edge = gone * 1.25f;  // the moving front, past the end by the time it is done
    const uint8_t* room = empty_.nv12.data();
    const uint8_t* person = alpha.data();
    // Squares are whole in both planes, so the colour stays with its brightness.
    crew_.Rows((H + cell - 1) / cell, [&](uint32_t a, uint32_t b) {
        for (uint32_t cy = a; cy < b; ++cy) {
            const uint32_t y0 = cy * cell, y1 = std::min(H, y0 + cell);
            for (uint32_t x0 = 0; x0 < W; x0 += cell) {
                const uint32_t x1 = std::min(W, x0 + cell);
                const float when = 0.62f * y0 / H + 0.38f * (Hash(x0 / cell, cy) & 1023) / 1023.0f;  // 0 to 1
                const float past = edge - when;
                if (past < 0) continue;
                const uint32_t k = lit ? person[std::min(qh - 1, (y0 + cell / 2) * qh / H) * qw + std::min(qw - 1, (x0 + cell / 2) * qw / W)] : 0;
                const float glow = std::max(0.0f, 1 - past / 0.2f) * k / 255.0f;
                const int g = int(glow * 256);
                for (uint32_t y = y0; y < y1; ++y) {
                    uint8_t* d = &frame.nv12[size_t{y} * W];
                    const uint8_t* r = room + size_t{y} * W;
                    for (uint32_t x = x0; x < x1; ++x) d[x] = uint8_t(r[x] + ((235 - r[x]) * g >> 8));
                }
                for (uint32_t y = y0 / 2; y < y1 / 2; ++y) {
                    const size_t at = size_t{W} * H + size_t{y} * W;
                    for (uint32_t x = x0 & ~1u; x < x1; x += 2) {
                        frame.nv12[at + x] = uint8_t(room[at + x] + ((150 - room[at + x]) * g >> 8));
                        frame.nv12[at + x + 1] = uint8_t(room[at + x + 1] + ((110 - room[at + x + 1]) * g >> 8));
                    }
                }
            }
        }
    });
}

void Motion::Vanish(const Frame& frame, double now) {
    if (presence_ == Presence::Gone || presence_ == Presence::Leaving) {
        presence_ = Presence::Returning;
        changed_ = now;
        return;
    }
    FindOutline(now);
    if (!outline_ok_) { Say("Cannot vanish: your outline was not found.", true); return; }
    int used = 0;
    switch (room_.Fill(frame, small_, outline_, crew_, empty_, used)) {
        case Room::Fit::NoPhoto: Say("Scan the empty room first, from the tray menu.", true); return;
        case Room::Fit::WrongSize: Say("The webcam's size has changed. Scan the empty room again.", true); return;
        case Room::Fit::Moved: Say("The room does not match its photo. Has the laptop moved? Scan the empty room again.", true); return;
        case Room::Fit::Good: break;
    }
    empty_ready_ = false;
    presence_ = Presence::Leaving;
    changed_ = now;
}

void Motion::Commands(double now) {
    bool forget, reset;
    std::optional<bool> scan;
    {
        std::lock_guard hold(lock_);
        forget = std::exchange(want_forget_, false);
        reset = std::exchange(want_reset_, false);
        scan = std::exchange(want_scan_, std::nullopt);
    }
    if (forget) { room_.Forget(); Say("Room photos forgotten."); }
    if (reset) {
        if (presence_ != Presence::Here) { presence_ = Presence::Returning; changed_ = now; }
        if (frozen_) { frozen_ = false; freeze_at_ = now; }
        zoom_want_ = 1;
        zooming_ = false;
        pieces_.clear();
    }
    if (scan) {
        if (*scan) {
            scanner_.Start(now);
            Say("Step out of the picture and keep the room still. Listen for the beep.");
        } else {
            scanner_.Stop();
            Say(room_.Count() ? "Room scan finished." : "Room scan stopped. No photo was taken.");
        }
    }
}

void Motion::Process(Frame& frame, double now) {
    const double began = Clock();
    Settings settings;
    { std::lock_guard hold(lock_); settings = settings_; }
    outline_fresh_ = false;
    small_.Build(frame);
    const bool same = outline_.at.w == small_.At(2).w && outline_.at.h == small_.At(2).h;
    if (!same) { past_.clear(); outline_.at.at.clear(); if (presence_ != Presence::Here) presence_ = Presence::Here; frozen_ = false; }

    Commands(now);

    // Gestures, from the tracking thread or, in tests, right here.
    std::vector<std::pair<Read, double>> reads;
    if (settings.gestures && !scanner_.On()) {
        if (in_step_) Follow(frame, now);
        std::lock_guard hold(track_lock_);
        if (!in_step_ && !track_ready_) { track_frame_ = frame; track_at_ = now; track_ready_ = true; track_wake_.notify_one(); }
        reads.swap(reads_);
    } else {
        std::lock_guard hold(track_lock_);
        reads_.clear();
    }
    bool hand = !past_.empty() && past_.back().hand;
    {
        std::lock_guard hold(lock_);
        for (auto& [read, at] : reads) { Act(read, now); hand = read.hand_raised; }
    }
    bool vanish, freeze;
    { std::lock_guard hold(lock_); vanish = std::exchange(want_vanish_, false); freeze = std::exchange(want_freeze_, false); }

    if (scanner_.On()) {
        FindOutline(now);
        Frame photo;
        switch (scanner_.Update(frame, small_, outline_ok_ ? mask_.Share() : 1, now, photo)) {
            case Scanner::Step::Taken:
                room_.Add(photo);
                Say("Room photo " + std::to_string(room_.Count()) + " taken. To add another, sit, turn the chair, and step out again. Or finish the scan.", true);
                break;
            case Scanner::Step::GaveUp:
                { std::lock_guard hold(lock_); report_.scanning = false; }
                Say(room_.Count() ? "Room scan finished." : "Room scan stopped: the picture was never empty and still.", true);
                break;
            default: break;
        }
    }

    const bool frozen_now = frozen_;
    if (vanish) {
        if (frozen_now) { frozen_ = false; freeze_at_ = -10; }
        Vanish(frame, now);
    } else if (freeze && presence_ == Presence::Here) {
        if (frozen_) {
            thaw_wanted_ = true;  // but not while the hand that asked for it is still up
            thaw_wanted_at_ = now;
        } else if (!past_.empty()) {
            // A picture from before the hand came up, or everyone would see it frozen in the air.
            const Past* pick = &past_.front();
            for (const Past& p : past_) if (!p.hand && p.at < now - 0.3) pick = &p;
            ice_ = pick->frame;
            ice_alpha_ = pick->alpha;
            ice_ready_ = false;
            frozen_ = true;
            freeze_at_ = now;
        }
    }
    if (thaw_wanted_ && (!hand || now - thaw_wanted_at_ > 2.5)) { thaw_wanted_ = false; if (frozen_) { frozen_ = false; freeze_at_ = now; } }

    if (settings.blur || (settings.gestures && settings.allowed.freeze)) FindOutline(now);
    if (settings.gestures && !frozen_ && presence_ == Presence::Here && (past_.empty() || now - past_.back().at > 0.2)) {
        Past p;
        if (past_.size() >= 14) { p = std::move(past_.front()); past_.pop_front(); }
        p.frame = frame;
        p.alpha = outline_ok_ ? outline_.at : Plane{};
        p.at = now;
        p.hand = hand;
        past_.push_back(std::move(p));
    }

    const float t = float((now - changed_) / kDissolve);
    if (presence_ == Presence::Leaving && t >= 1) presence_ = Presence::Gone;
    if (presence_ == Presence::Returning && t >= 1) presence_ = Presence::Here;

    if (presence_ == Presence::Gone) {
        // From here on the live picture is not used at all.
        if (!empty_ready_ || empty_blurred_ != settings.blur) {
            empty_done_ = empty_;
            if (settings.blur) Blur(empty_done_, {}, true);
            empty_ready_ = true;
            empty_blurred_ = settings.blur;
        }
        const uint64_t sequence = frame.sequence;
        frame = empty_done_;
        frame.sequence = sequence;
        // A perfectly still picture looks wrong, so give it a webcam's faint flicker.
        uint8_t* p = frame.nv12.data();
        const size_t n = size_t{frame.width} * frame.height;
        uint32_t s = noise_;
        for (size_t i = 0; i + 8 <= n; i += 8) {
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            for (int k = 0; k < 8; ++k) { const int d = int(s >> (k * 4) & 3); p[i + k] = uint8_t(p[i + k] + (d == 0 && p[i + k] < 235) - (d == 1 && p[i + k] > 16)); }
        }
        noise_ = s;
    } else {
        Plane keep = settings.blur && outline_ok_ ? outline_.at : Plane{};
        if (presence_ != Presence::Here) {
            const float gone = presence_ == Presence::Leaving ? Ease(t) : 1 - Ease(t);
            FindOutline(now);
            Dissolve(frame, gone);
            // Squares that have gone are room, and are blurred like it.
            const uint32_t cell = std::max(4u, frame.height / 90) & ~1u;
            for (uint32_t y = 0; y < keep.h; ++y)
                for (uint32_t x = 0; x < keep.w; ++x) {
                    const uint32_t cx = x * frame.width / keep.w / cell, cy = y * frame.height / keep.h / cell;
                    const float when = 0.62f * (cy * cell) / frame.height + 0.38f * (Hash(cx, cy) & 1023) / 1023.0f;
                    const float past = gone * 1.25f - when;
                    if (past > 0) keep(x, y) *= std::max(0.0f, 1 - past / 0.2f);
                }
        }
        const float ice = float((now - freeze_at_) / kFade);
        const float mix = frozen_ ? std::min(1.0f, ice) : 1 - std::min(1.0f, ice);
        if (mix > 0 && (!ice_ready_ || ice_blurred_ != settings.blur)) {
            ice_done_ = ice_;
            if (settings.blur) Blur(ice_done_, ice_alpha_, true);
            ice_ready_ = true;
            ice_blurred_ = settings.blur;
        }
        if (mix >= 1) { const uint64_t sequence = frame.sequence; frame = ice_done_; frame.sequence = sequence; }
        else {
            if (settings.blur) Blur(frame, keep, false);
            if (mix > 0) Mix(frame, ice_done_, mix);
        }
    }

    // Zoom glides rather than jumps.
    const float dt = float(std::clamp(now - last_, 0.0, 0.2)), glide = 1 - std::exp(-dt * 9);
    last_ = now;
    zoom_ += (zoom_want_ - zoom_) * glide;
    look_ = look_ + (look_want_ - look_) * glide;
    if (std::abs(zoom_ - zoom_want_) < 0.002f) zoom_ = zoom_want_;
    if (zoom_ > 1.004f) Zoom(frame); else look_ = look_want_;
    if (!pieces_.empty()) DrawPieces(frame, now);

    std::lock_guard hold(lock_);
    report_.vanished = presence_ == Presence::Gone || presence_ == Presence::Leaving;
    report_.frozen = frozen_;
    report_.zoom = zoom_;
    report_.room_photos = int(room_.Count());
    if (!want_scan_) report_.scanning = scanner_.On();
    report_.picture_ms += (float(Clock() - began) * 1000 - report_.picture_ms) * 0.1f;
}

void Motion::Zoom(Frame& frame) {
    const uint32_t W = frame.width, H = frame.height;
    const float half = 0.5f / zoom_, cx = std::clamp(look_.x, half, 1 - half), cy = std::clamp(look_.y, half, 1 - half);
    spare_.resize(frame.nv12.size());
    const uint8_t* src = frame.nv12.data();
    const auto plane = [&](const uint8_t* from, uint8_t* to, uint32_t w, uint32_t h, uint32_t pitch, int ch) {
        struct At { uint32_t i; uint16_t f; };
        std::vector<At> xs(w);
        for (uint32_t x = 0; x < w; ++x) {
            const float p = std::clamp((cx - half + (x + 0.5f) / w / zoom_) * w - 0.5f, 0.0f, w - 1.001f);
            xs[x] = {uint32_t(p) * ch, uint16_t((p - uint32_t(p)) * 128)};
        }
        crew_.Rows(h, [&](uint32_t a, uint32_t b) {
            for (uint32_t y = a; y < b; ++y) {
                const float p = std::clamp((cy - half + (y + 0.5f) / h / zoom_) * h - 0.5f, 0.0f, h - 1.001f);
                const uint32_t iy = uint32_t(p), fy = uint32_t((p - iy) * 128);
                const uint8_t *t = from + size_t{iy} * pitch, *l = t + pitch;
                uint8_t* d = to + size_t{y} * pitch;
                for (uint32_t x = 0; x < w; ++x)
                    for (int c = 0; c < ch; ++c) {
                        const uint32_t i = xs[x].i + c, f = xs[x].f;
                        *d++ = uint8_t(((t[i] * (128 - f) + t[i + ch] * f) * (128 - fy) + (l[i] * (128 - f) + l[i + ch] * f) * fy + 8192) >> 14);
                    }
            }
        });
    };
    plane(src, spare_.data(), W, H, W, 1);
    plane(src + size_t{W} * H, spare_.data() + size_t{W} * H, W / 2, H / 2, W, 2);
    std::swap(frame.nv12, spare_);
}

// ---------------------------------------------------------------- Confetti and hearts

void Motion::Burst(Gesture kind, Point where, double now) {
    static const uint8_t bright[6][3] = {{190, 60, 150}, {110, 110, 220}, {160, 170, 60}, {210, 40, 140}, {130, 190, 110}, {180, 110, 190}};
    const auto roll = [this](float a, float b) { return std::uniform_real_distribution<float>(a, b)(chance_); };
    const bool hearts = kind == Gesture::Hearts;
    // Sizes and speeds are in picture heights, so they look the same at any resolution.
    for (int i = 0; i < (hearts ? 26 : 150); ++i) {
        Piece p;
        p.kind = hearts;
        p.x = where.x; p.y = where.y;
        const float a = hearts ? roll(-2.6f, -0.5f) : roll(-2.9f, -0.2f), v = hearts ? roll(0.1f, 0.45f) : roll(0.5f, 1.7f);
        p.vx = std::cos(a) * v; p.vy = std::sin(a) * v;
        p.spin = hearts ? roll(-0.6f, 0.6f) : roll(-9, 9);
        p.angle = hearts ? roll(-0.3f, 0.3f) : roll(0, 6.28f);
        p.size = hearts ? roll(0.02f, 0.05f) : roll(0.007f, 0.014f);
        p.born = float(now - std::floor(now / 1000) * 1000) + (hearts ? roll(0, 0.7f) : 0);
        p.life = hearts ? roll(1.8f, 2.8f) : roll(2.0f, 3.2f);
        const uint8_t* c = bright[chance_() % 6];
        for (int k = 0; k < 3; ++k) p.yuv[k] = c[k];
        if (hearts) { p.yuv[0] = uint8_t(roll(90, 130)); p.yuv[1] = 105; p.yuv[2] = 215; }
        pieces_.push_back(p);
    }
    if (pieces_.size() > 600) pieces_.erase(pieces_.begin(), pieces_.end() - 600);
}

void Motion::DrawPieces(Frame& frame, double now) {
    const int W = int(frame.width), H = int(frame.height);
    const float clock = float(now - std::floor(now / 1000) * 1000);
    std::erase_if(pieces_, [&](const Piece& p) { return clock - p.born > p.life || clock < p.born - 5; });
    for (const Piece& p : pieces_) {
        const float t = clock - p.born;
        if (t < 0) continue;
        // Position worked out afresh from the age, so that a slow picture does not slow the confetti.
        const float drag = 1.6f, run = (1 - std::exp(-drag * t)) / drag;
        const float x = p.x * W + p.vx * run * H + (p.kind ? std::sin(t * 2.5f + p.size * 400) * 0.012f * H : 0);
        const float y = p.y * H + (p.kind ? p.vy * run - 0.05f * t : p.vy * run + 0.33f * t * t) * H;
        const float fade = std::min(1.0f, (p.life - t) / 0.5f), angle = p.angle + p.spin * t;
        const float grow = p.kind ? std::min(1.0f, t / 0.25f) : 1, size = p.size * H * grow;
        const float flip = p.kind ? 1 : 0.35f + 0.65f * std::abs(std::cos(t * 7 + p.angle));  // tumbling
        const float c = std::cos(angle), s = std::sin(angle);
        const int reach = int(size * 1.5f) + 1;
        const int x0 = std::max(0, int(x) - reach), x1 = std::min(W - 1, int(x) + reach), y0 = std::max(0, int(y) - reach), y1 = std::min(H - 1, int(y) + reach);
        const int k = int(fade * 256);
        if (size < 1) continue;
        for (int py = y0; py <= y1; ++py)
            for (int px = x0; px <= x1; ++px) {
                const float dx = (px - x) / size, dy = (py - y) / size, u = dx * c + dy * s, v = -dx * s + dy * c;
                bool in;
                if (p.kind) { const float a = u * 1.25f, b = -v * 1.25f + 0.1f, q = a * a + b * b - 1; in = q * q * q - a * a * b * b * b <= 0; }
                else in = std::abs(u) <= 1 && std::abs(v) <= 0.6f * flip;
                if (!in) continue;
                uint8_t& l = frame.nv12[size_t(py) * W + px];
                l = uint8_t(l + ((p.yuv[0] - l) * k >> 8));
                if (!(px & 1) && !(py & 1)) {
                    uint8_t* q = &frame.nv12[size_t(W) * H + size_t(py / 2) * W + px];
                    q[0] = uint8_t(q[0] + ((p.yuv[1] - q[0]) * k >> 8));
                    q[1] = uint8_t(q[1] + ((p.yuv[2] - q[1]) * k >> 8));
                }
            }
    }
}

}  // namespace wcm
