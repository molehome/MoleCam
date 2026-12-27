#include "motion.h"

#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <utility>

namespace molecam {
namespace { class Clappers; const Clappers& Clapping(); }  // the clapping hands, further down
namespace {

constexpr double kFade = 0.25;
constexpr double kLeave = 1.1, kArrive = 0.8;  // how long a zap takes
constexpr double kFizzOut = 1.0, kFizzIn = 0.9;  // and the gentler one that leaves the room
constexpr float kMaxZoom = 3;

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

float Smooth(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.0f, 1.0f); return x * x * (3 - 2 * x); }
uint32_t Scramble(uint32_t a, uint32_t b) { a = a * 374761393u + b * 668265263u; a = (a ^ (a >> 13)) * 1274126177u; return a ^ (a >> 16); }
float Chance(uint32_t a, uint32_t b) { return (Scramble(a, b) & 0xFFFF) / 65536.0f; }

double Clock() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

}  // namespace

Motion::Motion(const std::wstring& models, unsigned helpers, bool in_step)
    : folder_(models), crew_(helpers), people_(models), room_(models, in_step), hands_(models), faces_(models), in_step_(in_step) {
    Clapping();  // draws them now, not in the middle of a call
    if (!in_step_) tracker_ = std::thread([this] { Track(); });
}

Motion::~Motion() {
    { std::lock_guard hold(track_lock_); closing_ = true; }
    track_wake_.notify_all();
    if (tracker_.joinable()) tracker_.join();
}

// ---------------------------------------------------------------- Controls

void Motion::Use(const Settings& s) { std::lock_guard hold(lock_); settings_ = s; }
void Motion::ToggleVanish(bool at_once) { std::lock_guard hold(lock_); (at_once ? want_black_ : want_vanish_) = true; }
void Motion::ToggleFreeze() { std::lock_guard hold(lock_); want_freeze_ = true; }
void Motion::Reset() { std::lock_guard hold(lock_); want_reset_ = true; }
void Motion::Pretend(const Read& read) { std::lock_guard hold(track_lock_); asked_.push_back(read); }
void Motion::Celebrate(Gesture kind) { std::lock_guard hold(track_lock_); Read r; r.fired = kind; r.where = {0.5f, 0.75f}; asked_.push_back(r); }
Report Motion::Now() const { std::lock_guard hold(lock_); return report_; }

void Motion::Forget() {
    outline_ok_ = false;
    outline_.at.clear();
    hands_seen_.clear();
    room_.Forget();
    room_said_ = empty_ = false;
    std::lock_guard hold(track_lock_);
    reads_.clear();
    track_frame_ = {};
    track_ready_ = false;
}

void Motion::Leave() {
    Forget();
    if (frozen_ || leaving_) vanished_ = true;
    leaving_ = arriving_ = fizz_ = false;
    frozen_ = false;
    freeze_at_ = -10;
    ice_ = ice_done_ = {};
    ice_alpha_ = {};
    std::lock_guard hold(lock_);
    report_.vanished = vanished_;
    report_.empty = false;
    report_.frozen = false;
}

void Motion::Say(const std::string& note) {
    std::lock_guard hold(lock_);
    report_.note = note;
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
    bool explain;
    { std::lock_guard hold(lock_); allowed = settings_.allowed; explain = settings_.explain; }
    Read read;
    std::string seen;
    try {
        track_small_.Build(frame);
        const auto hands = hands_.Find(track_small_, at);
        // The face matters only when there is a hand that might be touching it.
        std::optional<Face> face;
        if (!hands.empty()) {
            float across = 0;
            for (const Hand& h : hands) across += h.Palm().x / hands.size();
            face = faces_.Find(track_small_, across);
        }
        read = reader_.Update(hands, face, at, allowed);
        if (explain) seen = Explain(hands, face) + (hands.empty() ? "" : reader_.Claps());
        for (Point* p : {&read.where, &read.zoom_from, &read.zoom_at}) { p->x /= frame.width; p->y /= frame.height; }
    } catch (const std::exception&) {
        Say("Gesture tracking had a problem and skipped a picture.");
    }
    {
        std::lock_guard hold(track_lock_);
        reads_.emplace_back(read, at);
    }
    std::lock_guard hold(lock_);
    report_.seen = seen;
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
        case Gesture::Vanish:
            if (vanished_ && firmly_) {
                report_.note = "You used the shortcut to hide, so only it or the tray menu can bring you back.";
                ++report_.note_id;
            } else {
                want_vanish_ = true;
            }
            break;
        case Gesture::Confetti:
        case Gesture::Hearts:
        case Gesture::Applause:
            // Nobody should burst into confetti while they are supposed to be invisible.
            if (!vanished_ && !leaving_ && !frozen_) { Burst(r.fired, r.where, now, r.more); report_.parties += !r.more; }
            break;
        default: break;
    }
}

// ---------------------------------------------------------------- The picture

void Motion::FindOutline(double now) {
    if (outline_fresh_) return;
    outline_fresh_ = true;
    Plane before = std::move(outline_);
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
    Plane &p = outline_, guide, gp, gg;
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
    // The model often misses hands, and hands are the whole point here, so add the ones being tracked.
    if (now - hands_at_ < 0.15) {
        const float k = float(l.w) / small_.Width();
        static const int bones[][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {0, 5}, {5, 6}, {6, 7}, {7, 8}, {5, 9}, {9, 10}, {10, 11}, {11, 12}, {9, 13},
                                       {13, 14}, {14, 15}, {15, 16}, {13, 17}, {17, 18}, {18, 19}, {19, 20}, {0, 17}, {0, 9}, {0, 13}};
        for (const Hand& hand : hands_seen_) {
            const float thick = hand.Size() * k * 0.13f;
            for (const auto& bone : bones) {
                const Point a = hand.at[bone[0]] * k, d = hand.at[bone[1]] * k - a;
                const float width = bone[0] == 0 || bone[1] == 9 || bone[1] == 13 || bone[1] == 17 ? thick * 1.8f : thick, soft = width * 1.5f, across = Dot(d, d) + 1e-3f;
                const int x0 = std::max(0, int(std::min(a.x, a.x + d.x) - soft)), x1 = std::min(int(l.w) - 1, int(std::max(a.x, a.x + d.x) + soft) + 1);
                const int y0 = std::max(0, int(std::min(a.y, a.y + d.y) - soft)), y1 = std::min(int(l.h) - 1, int(std::max(a.y, a.y + d.y) + soft) + 1);
                for (int y = y0; y <= y1; ++y)
                    for (int x = x0; x <= x1; ++x) {
                        const Point at{float(x) - a.x, float(y) - a.y};
                        const float far_ = Length(at - d * std::clamp(Dot(at, d) / across, 0.0f, 1.0f));
                        const float in = std::clamp((soft - far_) / (soft - width + 1e-3f), 0.0f, 1.0f);
                        // Expressed so that it survives the filter's own sum below.
                        float& v = p.at[size_t(y) * l.w + x];
                        const float now_ = gp.at[size_t(y) * l.w + x] * guide.at[size_t(y) * l.w + x] + v;
                        if (in > now_) v += in - now_;
                    }
            }
        }
    }
    const bool steady = before.at.size() == n;
    for (size_t i = 0; i < n; ++i) {
        float v = std::clamp((gp.at[i] * guide.at[i] + p.at[i] - 0.4f) * 2.6f, 0.0f, 1.0f);
        // Take the shimmer out of edges, without lagging behind real movement.
        if (steady) { const float d = std::abs(v - before.at[i]); v = before.at[i] + (v - before.at[i]) * std::min(1.0f, 0.45f + d); }
        p.at[i] = v;
    }
    outline_ok_ = true;
}

// Blurs everything but the person. With no outline to go by, it blurs everything.
void Motion::Blur(Frame& frame, const Plane& alpha, bool keep) {
    static thread_local Pyramid own;
    own.Build(frame);
    const auto& l = own.At(2);
    const uint32_t w = l.w, h = l.h, cw = l.cw, ch = l.ch, W = frame.width, H = frame.height;
    const bool cut = alpha.w == w && alpha.h == h;
    Plane y, weight, u, v, small_weight;
    // With nobody to put back, what was behind them has to be made up, from well outside their edges and from far away if need be.
    Plane wide;
    if (cut && !keep) { wide = alpha; Grow(wide, std::max(2, int(h / 40))); }
    const Plane& cover = cut && !keep ? wide : alpha;
    const float least = keep ? 0.002f : 1e-6f;
    y.Size(w, h); weight.Size(w, h); u.Size(cw, ch); v.Size(cw, ch); small_weight.Size(cw, ch);
    // The person is left out of the blur, so that no glow of them spreads into the room.
    for (size_t i = 0; i < y.at.size(); ++i) {
        const float k = cut ? 1 - std::min(1.0f, cover.at[i] * 1.5f) : 1;
        weight.at[i] = k * k + least;
        y.at[i] = l.y[i] * weight.at[i];
    }
    for (uint32_t j = 0; j < ch; ++j)
        for (uint32_t i = 0; i < cw; ++i) {
            const float k = weight(std::min(2 * i, w - 1), std::min(2 * j, h - 1));
            const uint8_t* c = l.uv + (size_t{j} * cw + i) * 2;
            small_weight(i, j) = k; u(i, j) = c[0] * k; v(i, j) = c[1] * k;
        }
    const int r = std::max(2, int(h / 24));
    const auto soften = [&](Plane& p, int near_, std::vector<float>& s) {
        if (keep) { BoxBlur(p, near_, 3, s); return; }
        Plane far_ = p, further = p;
        BoxBlur(p, near_, 3, s); BoxBlur(far_, near_ * 3, 3, s); BoxBlur(further, near_ * 7, 3, s);
        for (size_t i = 0; i < p.at.size(); ++i) p.at[i] += far_.at[i] * 0.02f + further.at[i] * 0.004f;
    };
    const std::function<void(uint32_t, uint32_t)> blur = [&](uint32_t a, uint32_t b) {
        std::vector<float> s;
        for (uint32_t i = a; i < b; ++i) {
            if (i == 0) soften(y, r, s);
            if (i == 1) soften(weight, r, s);
            if (i == 2) { soften(u, r / 2, s); soften(v, r / 2, s); soften(small_weight, r / 2, s); }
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
    if (cut && keep) ToBytes(alpha, 255, ba); else ba.assign(size_t{w} * h, 0);
    Enlarger full, chroma, chroma_alpha;
    full.Set(w, h, W, H);
    chroma.Set(cw, ch, W / 2, H / 2);
    chroma_alpha.Set(w, h, W / 2, H / 2);
    const uint8_t *pby = by.data(), *pbuv = buv.data(), *pba = ba.data();
    crew_.Rows(H / 2, [&](uint32_t a, uint32_t b) {
        std::vector<uint16_t> back(W + 2), stay(W + 2), s;
        for (uint32_t row = a * 2; row < b * 2; ++row) {
            full.Row(pby, row, 1, back.data(), s);
            full.Row(pba, row, 1, stay.data(), s);
            uint8_t* d = &frame.nv12[size_t{row} * W];
            for (uint32_t x = 0; x < W; ++x) {
                const uint32_t k = (stay[x] + 64u) >> 7;
                d[x] = uint8_t((d[x] * k + ((back[x] + 64u) >> 7) * (255 - k) + 128) * 257 >> 16);
            }
        }
        for (uint32_t row = a; row < b; ++row) {
            chroma.Row(pbuv, row, 2, back.data(), s);
            chroma_alpha.Row(pba, row, 1, stay.data(), s);
            uint8_t* d = &frame.nv12[size_t{W} * H + size_t{row} * W];
            for (uint32_t x = 0; x < W / 2; ++x) {
                const uint32_t k = (stay[x] + 64u) >> 7;
                for (int c = 0; c < 2; ++c) d[2 * x + c] = uint8_t((d[2 * x + c] * k + ((back[2 * x + c] + 64u) >> 7) * (255 - k) + 128) * 257 >> 16);
            }
        }
    });
}

void Motion::Process(Frame& frame, double now) {
    const double began = Clock();
    Settings settings;
    { std::lock_guard hold(lock_); settings = settings_; }
    outline_fresh_ = false;
    small_.Build(frame);
    if (frame.width != width_ || frame.height != height_) {  // a different webcam or mode
        width_ = frame.width;
        height_ = frame.height;
        outline_ok_ = false;
        room_.Forget();
        room_said_ = empty_ = fizz_ = false;
        outline_.at.clear();  // but a frozen picture stays, at its own size: only the person may bring back a live one
    }

    // Gestures, from the tracking thread or, in tests, right here.
    std::vector<std::pair<Read, double>> reads;
    if (settings.gestures) {
        if (in_step_) Follow(frame, now);
        std::lock_guard hold(track_lock_);
        if (!in_step_ && !track_ready_) { track_frame_ = frame; track_at_ = now; track_ready_ = true; track_wake_.notify_one(); }
        reads.swap(reads_);
    } else {
        std::lock_guard hold(track_lock_);
        reads_.clear();
    }
    {
        std::lock_guard hold(track_lock_);
        for (const Read& r : asked_) reads.emplace_back(r, -10.0);
        asked_.clear();
    }
    {
        std::lock_guard hold(lock_);
        for (auto& [read, at] : reads) { Act(read, now); hands_seen_ = std::move(read.hands); hands_at_ = at; }
    }
    bool vanish, black, freeze, reset;
    {
        std::lock_guard hold(lock_);
        vanish = std::exchange(want_vanish_, false);
        black = std::exchange(want_black_, false);
        freeze = std::exchange(want_freeze_, false);
        reset = std::exchange(want_reset_, false);
    }

    if (reset) {
        firmly_ = false;
        vanished_ = empty_ = fizz_ = leaving_ = arriving_ = frozen_ = zooming_ = false;
        freeze_at_ = -10;
        zoom_want_ = 1;
        pieces_.clear();
    }
    if (vanish || black) {
        // A frozen picture must not come alive for a moment on its way out, and asking twice means now.
        const bool gently = settings.zap && !black && !frozen_ && now - freeze_at_ > kFade;
        const bool room = settings.room && !black && !frozen_ && room_.Ready(frame.width, frame.height);
        if (vanished_ && empty_ && black) {
            empty_ = false;  // the shortcut always means black
            firmly_ = true;
            hidden_at_ = now;
        } else if (vanished_) {
            vanished_ = firmly_ = false;
            arriving_ = gently;
            fizz_ = empty_;
            empty_ = false;
        } else if (gently && !leaving_) {
            leaving_ = true;
            arriving_ = false;
            fizz_ = room;
        } else {
            vanished_ = true;
            firmly_ = black;
            empty_ = room;
            leaving_ = arriving_ = false;
            hidden_at_ = now;
        }
        if (settings.room && !room && !black && (leaving_ || vanished_))
            Say(room_.Broken() ? "The empty room could not be made, so others see black. Try reinstalling." : "The room has not been learned yet, so others see black.");
        zap_at_ = now;
        if (!settings.blur) outline_.at.clear();  // the last one may be old
        // Coming back is always to a live picture.
        frozen_ = false;
        freeze_at_ = -10;
        pieces_.clear();
    } else if (freeze && !vanished_ && !leaving_ && !arriving_) {
        frozen_ = !frozen_;
        freeze_at_ = now;
        if (frozen_) {
            if (settings.blur) FindOutline(now);
            ice_ = frame;
            ice_alpha_ = outline_ok_ ? outline_ : Plane{};
            ice_ready_ = false;
        }
    }

    float gone = 0;
    if (settings.card) FitCard(frame.width, frame.height);  // ready before it is wanted
    if (leaving_) {
        gone = float((now - zap_at_) / (fizz_ ? kFizzOut : kLeave));
        if (gone >= 1 || gone < 0) { leaving_ = false; vanished_ = true; empty_ = fizz_; hidden_at_ = now; }
    } else if (arriving_) {
        gone = 1 - float((now - zap_at_) / (fizz_ ? kFizzIn : kArrive));
        if (gone <= 0 || gone > 1) { arriving_ = false; gone = 0; }
    }

    if (vanished_ && empty_) {
        FindOutline(now);
        if (!settings.room || !Clear(frame, settings.blur)) {
            empty_ = false;
            hidden_at_ = now;
            Say("Lost track of the room, so others see black.");
        }
    }
    if (vanished_) {
        if (!empty_) Hide(frame, now, settings.card && !settings.room);  // the live picture is not used at all
        else if (zoom_want_ > 1.004f) { zoom_ = zoom_want_; look_ = look_want_; Zoom(frame); }
        zoom_ = zoom_want_;
        look_ = look_want_;
        last_ = now;
        Tell(began);
        return;
    }

    if (settings.blur || gone > 0) FindOutline(now);
    if (!settings.room) { room_.Forget(); room_said_ = false; }
    else if (gone <= 0 && !(now - learned_at_ < Room::kEvery && now >= learned_at_)) {
        learned_at_ = now;
        FindOutline(now);
        if (outline_ok_) room_.Learn(frame, small_, Person());
        const bool ready = room_.Ready(frame.width, frame.height);
        if (ready && !room_said_) Say("Room learned. You can vanish from it now.");
        room_said_ = ready;
    }
    const float ice = std::min(1.0f, float((now - freeze_at_) / kFade));
    // Pictures of different sizes cannot be blended, so then the frozen one takes over at once.
    const float mix = !frozen_ ? 1 - ice : ice_.width == frame.width && ice_.height == frame.height ? ice : 1;
    if (mix > 0 && (!ice_ready_ || ice_blurred_ != settings.blur)) {
        ice_done_ = ice_;
        if (settings.blur) Blur(ice_done_, ice_alpha_);
        ice_ready_ = true;
        ice_blurred_ = settings.blur;
    }
    if (mix >= 1) {
        const uint64_t sequence = frame.sequence;
        frame = ice_done_;
        frame.sequence = sequence;
    } else {
        if (gone > 0 && fizz_) Fizzle(frame, gone, now, settings.blur);
        else if (gone > 0) Zap(frame, gone, now, settings.blur);
        else if (settings.blur) Blur(frame, outline_ok_ ? outline_ : Plane{});
        if (mix > 0) Mix(frame, ice_done_, mix);
    }

    // Zoom glides rather than jumps.
    const float dt = float(std::clamp(now - last_, 0.0, 0.2)), glide = 1 - std::exp(-dt * 9);
    last_ = now;
    zoom_ += (zoom_want_ - zoom_) * glide;
    look_ = look_ + (look_want_ - look_) * glide;
    if (std::abs(zoom_ - zoom_want_) < 0.002f) zoom_ = zoom_want_;
    if (zoom_ > 1.004f) Zoom(frame); else look_ = look_want_;
    if (!pieces_.empty()) DrawPieces(frame, now);

    Tell(began);
}

// Reads the mole's picture the first time, and fits it to the size wanted. False if it is missing.
bool Motion::FitCard(uint32_t w, uint32_t h) {
    if (!card_read_) {
        card_read_ = true;
        card_full_ = LoadPicture(std::filesystem::path(folder_).parent_path() / "pictures" / "after_hours.nv12", 1920, 1080);
    }
    if (card_full_.nv12.empty()) return false;
    if (card_.width != w || card_.height != h) card_ = Fill(card_full_, w, h);
    return true;
}

// Black, or the mole at its molehill. Nothing of the webcam's picture gets this far.
void Motion::Hide(Frame& frame, double now, bool card) {
    const size_t luma = size_t{frame.width} * frame.height;
    if (!card || !FitCard(frame.width, frame.height)) {
        std::fill_n(frame.nv12.begin(), luma, uint8_t(16));
        std::fill(frame.nv12.begin() + ptrdiff_t(luma), frame.nv12.end(), uint8_t(128));
        return;
    }
    std::copy(card_.nv12.begin(), card_.nv12.end(), frame.nv12.begin());
    // A moment of dim static, like an old set finding the channel.
    const float fuzz = 1 - Smooth(0, 0.35f, float(now - hidden_at_));
    if (fuzz <= 0) return;
    const int k = int(fuzz * 256);
    const uint32_t tick = uint32_t(std::fmod(now * 30, 1e6));
    crew_.Rows(frame.height, [&](uint32_t a, uint32_t b) {
        for (uint32_t y = a; y < b; ++y) {
            uint8_t* d = &frame.nv12[size_t{y} * frame.width];
            for (uint32_t x = 0; x < frame.width; ++x) d[x] = uint8_t((d[x] * (256 - k) + (16 + (Scramble(x / 2 + tick * 7919, y / 2) & 63)) * k) >> 8);
        }
    });
    for (size_t i = luma; i < frame.nv12.size(); ++i) frame.nv12[i] = uint8_t((frame.nv12[i] * (256 - k) + 128 * k) >> 8);
}

const Plane& Motion::Person() {
    const auto& l = small_.At(2);
    Plane coarse;
    coarse.Size(mask_.w, mask_.h);
    for (size_t i = 0; i < coarse.at.size(); ++i) coarse.at[i] = mask_.at[i] / 255.0f;
    person_.Size(l.w, l.h);
    Resize(coarse, person_);
    for (size_t i = 0; i < person_.at.size(); ++i) person_.at[i] = person_.at[i] > 0.15f || outline_.at[i] > 0.1f ? 1.0f : 0.0f;
    return person_;
}

bool Motion::Clear(Frame& frame, bool blur) {
    if (!outline_ok_ || !room_.Empty(frame, small_, Person(), crew_, plate_)) return false;
    std::copy(plate_.nv12.begin(), plate_.nv12.end(), frame.nv12.begin());
    if (blur) Blur(frame, {});
    return true;
}

// Leaves the room as it is. The person fizzles, swells a little, and pops. Coming back is the same in reverse.
void Motion::Fizzle(Frame& frame, float gone, double now, bool blur) {
    const uint32_t W = frame.width, H = frame.height, w = small_.At(2).w, h = small_.At(2).h;
    spare_ = frame.nv12;  // the person, from before they were taken out
    if (!Clear(frame, blur)) {
        fizz_ = false;
        if (arriving_) { arriving_ = false; if (blur) Blur(frame, outline_ok_ ? outline_ : Plane{}); return; }
        Say("Lost track of the room, so others see black.");
        Zap(frame, gone, now, blur);
        return;
    }
    const Plane& body = outline_;
    float sum = 0, mx = 0, top = float(h), low = 0;
    for (uint32_t y = 0; y < h; ++y) for (uint32_t x = 0; x < w; ++x)
        if (const float a = body(x, y); a > 0.5f) { sum += a; mx += a * x; top = std::min(top, float(y)); low = std::max(low, float(y)); }
    if (sum <= 0) return;  // nobody there
    const float T = float(std::fmod(now, 1000.0));
    const float cx = mx / sum * W / w, y0 = top * H / h, y1 = std::max(low * H / h, y0 + 1), cy = (y0 + y1) / 2, tall = y1 - y0;
    constexpr float kPop = 0.74f;  // when the fizzing is over
    const float fizz = Smooth(0, kPop, gone), pop = std::clamp((gone - kPop) / 0.12f, 0.0f, 1.0f), after = std::clamp((gone - kPop - 0.07f) / (0.93f - kPop), 0.0f, 1.0f);
    const float size = std::max(0.0f, 1 + 0.05f * Smooth(kPop - 0.1f, kPop, gone) - 1.05f * pop * pop * pop);
    const uint32_t beat = uint32_t(T * 20), grain = std::max(2u, H / 270);
    const float ring = tall * (0.10f + 0.42f * std::sqrt(after)), thick = H * 0.012f * (1 - after) + 1, bright = after > 0 && after < 1 ? (1 - after) * (1 - after) : 0;
    struct Fleck { float x, y, r; };
    std::vector<Fleck> flecks;  // thrown off by the pop
    if (bright > 0)
        for (uint32_t i = 0; i < 34; ++i) {
            const float a = (i + Chance(i, 11)) * 0.1848f, far_ = ring * (0.75f + 0.75f * Chance(i, 12));
            flecks.push_back({cx + std::cos(a) * far_, cy + std::sin(a) * far_, H * 0.0045f * (0.5f + Chance(i, 13)) * (1 - after) + 0.5f});
        }
    const uint8_t *live = spare_.data(), *live_uv = live + size_t{W} * H;
    crew_.Rows(H / 2, [&](uint32_t a, uint32_t b) {
        for (uint32_t pair = a; pair < b; ++pair) {
            const float y = pair * 2 + 1.0f;
            // A slight shiver, line by line.
            const uint32_t band = pair * 2 * 90 / H;
            const float shiver = Chance(band, beat) > 1 - 0.45f * fizz ? (Chance(band + 500, beat) - 0.5f) * W * 0.012f * fizz : 0;
            const float sy = size > 0.01f ? cy + (y - cy) / size : -1e6f;
            uint8_t *d0 = &frame.nv12[size_t{pair} * 2 * W], *duv = &frame.nv12[size_t{W} * H + size_t{pair} * W];
            for (uint32_t x = 0; x + 1 < W; x += 2) {
                float k = 0, spark = 0, sx = 0;
                if (size > 0.01f) {
                    sx = cx + (x + 1.0f - cx) / size - shiver;
                    const float qx = sx * w / W - 0.5f, qy = sy * h / H - 0.5f;
                    if (qx >= -0.5f && qy >= -0.5f && qx < w && qy < h) k = body.Sample(qx, qy);
                    if (k > 0 && fizz > 0) {
                        // Specks of them wink out, and more of them all the time, from the edges in.
                        const float edge = 1 - k, luck = Chance(x / grain + beat * 131, pair * 2 / grain);
                        const float lost = fizz * (0.13f + edge * 1.1f);
                        if (luck < lost) { spark = luck > lost - 0.02f ? 60 * k : 0; k *= 0.25f; }
                        else if (luck > 1 - 0.012f * fizz) spark = 45 * k;
                    }
                }
                if (bright > 0) {
                    const float dx = x + 1.0f - cx, dy = y - cy, off = (std::sqrt(dx * dx + dy * dy) - ring) / thick;
                    if (off > -3 && off < 3) { const float q = 1 - off * off / 9; spark += 95 * bright * q * q; }
                    for (const Fleck& f : flecks) {
                        const float ex = x + 1.0f - f.x, ey = y - f.y, e = ex * ex + ey * ey, r = f.r * f.r * 4;
                        if (e < r) spark += 150 * (1 - e / r) * (1 - after);
                    }
                }
                if (k <= 0 && spark <= 0) continue;
                for (uint32_t j = 0; j < 2; ++j)
                    for (uint32_t i = 0; i < 2; ++i) {
                        uint8_t& d = d0[size_t{j} * W + x + i];
                        float v = d;
                        if (k > 0) {
                            const uint32_t px = uint32_t(std::clamp(sx + i - 1.0f, 0.0f, W - 1.0f)), py = uint32_t(std::clamp(sy + j - 1.0f, 0.0f, H - 1.0f));
                            v += (live[size_t{py} * W + px] - v) * k;
                        }
                        d = uint8_t(std::clamp(v + spark, 16.0f, 235.0f));
                    }
                float u = duv[x], c = duv[x + 1];
                if (k > 0) {
                    const size_t at = size_t(std::clamp(sy / 2, 0.0f, H / 2 - 1.0f)) * W + size_t(std::clamp(sx / 2, 0.0f, W / 2 - 1.0f)) * 2;
                    u += (live_uv[at] - u) * k; c += (live_uv[at + 1] - c) * k;
                }
                const float cool = std::min(0.5f, spark / 160);
                duv[x] = uint8_t(u + (142 - u) * cool); duv[x + 1] = uint8_t(c + (116 - c) * cool);
            }
        }
    });
}

// Part of the way out of existence: 0 is all there, 1 is gone, and then the room goes dark too.
void Motion::Zap(Frame& frame, float gone, double now, bool blur) {
    const uint32_t W = frame.width, H = frame.height, w = small_.At(2).w, h = small_.At(2).h;
    const float T = float(std::fmod(now, 1000.0));
    Plane body = outline_;
    const bool found = outline_ok_ && body.w == w && body.h == h;
    if (!found) { body.Size(w, h); std::fill(body.at.begin(), body.at.end(), 1.0f); }  // then the whole picture goes

    // The room without them: what is behind them can only be guessed at, so there it is blurred.
    plate_ = frame;
    if (found) Blur(plate_, body, false);
    else { std::fill_n(plate_.nv12.begin(), size_t{W} * H, uint8_t(16)); std::fill(plate_.nv12.begin() + ptrdiff_t(size_t{W} * H), plate_.nv12.end(), uint8_t(128)); }
    Plane hole;
    if (found && !blur) { hole = body; Grow(hole, std::max(1, int(h / 40))); BoxBlur(hole, std::max(1, int(h / 60)), 2, scratch_); }
    Plane glow = body;
    BoxBlur(glow, std::max(1, int(h / 22)), 2, scratch_);

    // Where they are
    float sum = 0, mid = 0, top = float(h), low = 0;
    for (uint32_t y = 0; y < h; ++y) for (uint32_t x = 0; x < w; ++x)
        if (const float a = body(x, y); a > 0.5f) { sum += a; mid += a * x; top = std::min(top, float(y)); low = std::max(low, float(y)); }
    mid = sum > 0 ? mid / sum * W / w : W / 2.0f;
    top = top * H / h; low = std::max(low * H / h, top + 1);

    const float wave = Smooth(0, 0.35f, gone), thin = 1 - 0.985f * Smooth(0.45f, 0.82f, gone), heat = Smooth(0.35f, 0.8f, gone);
    const float shrink = Smooth(0.82f, 0.97f, gone), dust = Smooth(0.5f, 0.95f, gone) * 0.75f, room = 1 - Smooth(0.8f, 1, gone);
    const float centre = (top + low) / 2, tall = (low - top) / 2 * (1 - shrink) + H * 0.004f;
    const uint32_t beat = uint32_t(T * 12), grain = std::max(2u, H / 120);
    const Frame& back = plate_;
    spare_.resize(frame.nv12.size());

    struct Spot { float person, light; float x; float y; };
    // What covers a point: how much of them, how much glow, and which part of the live picture to take.
    const auto spot = [&](float x, float y, float shift) {
        const float sx = mid + (x - mid - shift) / thin, sy = y;
        const float qx = sx * w / W - 0.5f, qy = sy * h / H - 0.5f;
        Spot s{0, 0, sx, sy};
        const bool inside = qx >= 0 && qx < w;
        s.person = inside ? body.Sample(qx, qy) : 0;
        s.light = inside ? glow.Sample(qx, qy) : 0;
        const float past = std::abs(y - centre) - tall;  // the beam closes up from both ends
        if (shrink > 0 && past > 0) { const float k = std::max(0.0f, 1 - past / (H * 0.03f)); s.person *= k; s.light *= k; }
        return s;
    };
    const auto shift_at = [&](uint32_t row) {
        const float y = float(row) / H;
        float s = W * 0.045f * wave * (0.6f * std::sin(y * 38 + T * 21) + 0.4f * std::sin(y * 15 - T * 13));
        const uint32_t band = row * 26 / H;
        if (Chance(band, beat) > 1 - 0.3f * wave) s += (Chance(band + 97, beat) - 0.5f) * W * 0.16f * wave;  // torn strips
        return s * (0.15f + 0.85f * thin);
    };
    // Bright wavy lines running over them
    const auto lines = [&](float x, float y) {
        float v = 0;
        for (int i = 0; i < 4; ++i) {
            const float at = top + (low - top) * std::fmod(i * 0.25f + T * 0.9f, 1.0f) + H * 0.018f * std::sin(x / H * 26 + T * 24 + i * 2.1f);
            const float d = (y - at) / (H * 0.0045f);
            if (const float q = 1 - d * d / 16; q > 0) v += q * q * (0.25f + q * q * q * q);
        }
        return v * wave;
    };
    const uint8_t *live = frame.nv12.data(), *live_uv = live + size_t{W} * H, *plate = back.nv12.data(), *plate_uv = plate + size_t{W} * H;
    uint8_t *out = spare_.data(), *out_uv = out + size_t{W} * H;
    crew_.Rows(H / 2, [&](uint32_t a, uint32_t b) {
        for (uint32_t pair = a; pair < b; ++pair) {
            const float shift = shift_at(pair * 2);
            for (uint32_t r = 0; r < 2; ++r) {
                const uint32_t row = pair * 2 + r;
                const bool dim = row * 180 / H % 2;  // scan lines
                const uint8_t *from_plate = plate + size_t{row} * W, *from_live = live + size_t{row} * W;
                uint8_t* to = out + size_t{row} * W;
                // Two points at a time share everything but the picture itself: the soft parts do not need more.
                for (uint32_t x = 0; x + 1 < W; x += 2) {
                    const float behind = !blur && found ? hole.Sample((x + 1.0f) * w / W - 0.5f, (row + 0.5f) * h / H - 0.5f) : 1;
                    const Spot s = spot(x + 0.5f, float(row), shift);
                    const bool busy = s.light > 0.004f || s.person > 0;
                    float k = s.person, add = 0;
                    if (busy) {
                        if (dust > 0) {
                            const float left = Chance(x / grain + 4001, row / grain) - dust;
                            if (left < 0) k = 0; else if (left < 0.06f) add = 90 * k;  // each speck flares as it goes
                        }
                        add += s.light * (1 - s.person) * 150 * wave * (0.5f + 0.5f * heat);
                        if (wave > 0 && shrink < 1) add += lines(x + 0.5f, float(row)) * 105 * std::min(1.0f, s.light * 1.6f) * (1 - shrink);
                    }
                    for (uint32_t i = x; i < x + 2; ++i) {
                        float v = from_live[i] + (from_plate[i] - from_live[i]) * behind;
                        v = 16 + (v - 16) * room;
                        if (busy) {
                            float p = from_live[uint32_t(std::clamp(s.x + (i == x ? -0.5f : 0.5f), 0.0f, W - 1.0f))];
                            p += (225 - p) * heat * 0.9f;
                            if (dim) p *= 1 - 0.28f * wave * (1 - heat);
                            v += (p - v) * k + add;
                        }
                        to[i] = uint8_t(std::clamp(v, 16.0f, 235.0f));
                    }
                }
            }
            for (uint32_t x = 0; x < W / 2; ++x) {
                const size_t at = size_t{pair} * W + 2 * x;
                float u = plate_uv[at], c = plate_uv[at + 1];
                if (!blur && found) { const float k = hole.Sample((2 * x + 1.0f) * w / W - 0.5f, (2 * pair + 1.0f) * h / H - 0.5f); u = live_uv[at] * (1 - k) + u * k; c = live_uv[at + 1] * (1 - k) + c * k; }
                u = 128 + (u - 128) * room; c = 128 + (c - 128) * room;
                const Spot s = spot(2 * x + 0.5f, 2 * pair + 0.5f, shift);
                if (s.light > 0.004f || s.person > 0) {
                    float k = s.person;
                    if (dust > 0 && Chance(2 * x / grain + 4001, 2 * pair / grain) < dust) k = 0;
                    // The colours part company, then all turn electric blue.
                    const float apart = W * 0.012f * wave;
                    const size_t ua = size_t{pair} * W + 2 * size_t(std::clamp((s.x - apart) / 2, 0.0f, W / 2 - 1.0f)), ca = size_t{pair} * W + 2 * size_t(std::clamp((s.x + apart) / 2, 0.0f, W / 2 - 1.0f));
                    const float blue = std::min(1.0f, 0.35f * wave + 0.75f * heat);
                    const float pu = live_uv[ua] + (160 - live_uv[ua]) * blue, pc = live_uv[ca + 1] + (100 - live_uv[ca + 1]) * blue;
                    u += (pu - u) * k; c += (pc - c) * k;
                    const float tint = std::min(1.0f, s.light * wave * 1.2f) * (1 - s.person * 0.75f);
                    u += (172 - u) * tint; c += (88 - c) * tint;
                }
                out_uv[at] = uint8_t(std::clamp(u, 16.0f, 240.0f));
                out_uv[at + 1] = uint8_t(std::clamp(c, 16.0f, 240.0f));
            }
        }
    });
    std::swap(frame.nv12, spare_);
}

void Motion::Tell(double began) {
    std::lock_guard hold(lock_);
    report_.vanished = vanished_;
    report_.empty = vanished_ && empty_;
    report_.frozen = frozen_;
    report_.zoom = zoom_;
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

// ---------------------------------------------------------------- Confetti, hearts and clapping hands

namespace {

// A pair of clapping hands, drawn once in a few positions, from wide apart to touching. Our own drawing, made of rounded strokes.
class Clappers {
public:
    static constexpr int kSide = 112, kSteps = 6;
    static constexpr float kSpan = 2.5f;  // how much of the drawing it holds
    struct Speck { uint8_t yuv[3], cover; };
    Clappers() : dots_(size_t{kSide} * kSide * kSteps) {
        constexpr int kFine = 3;  // smooth edges
        for (int step = 0; step < kSteps; ++step)
            for (int y = 0; y < kSide; ++y)
                for (int x = 0; x < kSide; ++x) {
                    float sum[3] = {};
                    int hits = 0;
                    for (int s = 0; s < kFine * kFine; ++s) {
                        const Point at{((x + (s % kFine + 0.5f) / kFine) / kSide - 0.5f) * kSpan, ((y + (s / kFine + 0.5f) / kFine) / kSide - 0.5f) * kSpan};
                        if (const float* c = Colour(at, float(step) / (kSteps - 1))) { ++hits; for (int k = 0; k < 3; ++k) sum[k] += c[k]; }
                    }
                    Speck& d = dots_[(size_t(step) * kSide + y) * kSide + x];
                    d.cover = uint8_t(hits * 255 / (kFine * kFine));
                    if (!hits) continue;
                    const float r = sum[0] / hits, g = sum[1] / hits, b = sum[2] / hits;
                    d.yuv[0] = uint8_t(16 + 0.183f * r + 0.614f * g + 0.062f * b);
                    d.yuv[1] = uint8_t(128 - 0.101f * r - 0.339f * g + 0.439f * b);
                    d.yuv[2] = uint8_t(128 + 0.439f * r - 0.399f * g - 0.040f * b);
                }
    }
    // Across and down from -1 to 1.
    const Speck* At(float u, float v, int step) const {
        const int x = int((u / kSpan + 0.5f) * kSide), y = int((v / kSpan + 0.5f) * kSide);
        return x < 0 || y < 0 || x >= kSide || y >= kSide ? nullptr : &dots_[(size_t(step) * kSide + y) * kSide + x];
    }

private:
    struct Stroke { Point from, to; float thick; };
    static float Outside(Point p, const Stroke& s) {
        const Point a = p - s.from, b = s.to - s.from;
        return Length(a - b * std::clamp(Dot(a, b) / Dot(b, b), 0.0f, 1.0f)) - s.thick;
    }
    static const float* Colour(Point p, float shut) {
        static const float kLine[] = {150, 84, 18}, kNear[] = {255, 205, 66}, kFar[] = {246, 178, 44}, kSpark[] = {255, 236, 150};
        // One hand, upright, its palm towards the other. The other is its mirror image, behind it.
        static const Stroke kHand[] = {{{0.02f, 0.42f}, {0.04f, 0.10f}, 0.235f}, {{-0.13f, 0.02f}, {-0.17f, -0.44f}, 0.078f}, {{0.01f, 0.0f}, {0.02f, -0.56f}, 0.082f},
                                       {{0.14f, 0.02f}, {0.20f, -0.50f}, 0.078f}, {{0.22f, 0.10f}, {0.35f, -0.32f}, 0.070f}, {{-0.12f, 0.34f}, {-0.33f, 0.04f}, 0.080f}};
        constexpr float kEdge = 0.038f;
        for (const bool behind : {false, true}) {
            const float turn = 0.42f - 0.32f * shut, c = std::cos(turn), s = std::sin(turn);
            Point q{behind ? -p.x : p.x, p.y};
            q = q - Point{0.42f - 0.26f * shut, 0.72f - (behind ? 0.05f : 0.0f)};       // about the wrist
            q = Point{q.x * c + q.y * s, -q.x * s + q.y * c} + Point{0.02f, 0.62f};
            float away = 1e9f;
            for (const Stroke& stroke : kHand) away = std::min(away, Outside(q, stroke));
            if (away < 0) return behind ? kFar : kNear;
            if (away < kEdge) return kLine;
        }
        if (shut > 0.75f)  // and a crack in the air as they meet
            for (const Stroke& ray : {Stroke{{0.0f, -0.80f}, {0.0f, -0.98f}, 0.032f}, {{-0.36f, -0.74f}, {-0.47f, -0.90f}, 0.032f}, {{0.36f, -0.74f}, {0.47f, -0.90f}, 0.032f}})
                if (Outside(p, ray) < 0) return kSpark;
        return nullptr;
    }
    std::vector<Speck> dots_;
};

const Clappers& Clapping() { static const Clappers once; return once; }

}  // namespace

void Motion::Burst(Gesture kind, Point where, double now, bool more) {
    static const uint8_t bright[6][3] = {{190, 60, 150}, {110, 110, 220}, {160, 170, 60}, {210, 40, 140}, {130, 190, 110}, {180, 110, 190}};
    const auto roll = [this](float a, float b) { return std::uniform_real_distribution<float>(a, b)(chance_); };
    const bool hearts = kind == Gesture::Hearts;
    // Sizes and speeds are in picture heights, so they look the same at any resolution.
    if (kind == Gesture::Applause) {
        for (int i = 0; i < (more ? 4 : 14); ++i) {  // a few more with every clap
            Piece p{};
            p.kind = 2;
            p.x = where.x; p.y = where.y;
            const float a = roll(-2.7f, -0.44f), v = roll(0.25f, 1.0f);
            p.vx = std::cos(a) * v; p.vy = std::sin(a) * v;
            p.spin = roll(-0.25f, 0.25f);
            p.angle = roll(-0.35f, 0.35f);
            p.size = roll(0.036f, 0.07f);
            p.born = float(now - std::floor(now / 1000) * 1000) + (more ? roll(0, 0.15f) : roll(0, 0.5f));
            p.life = roll(1.6f, 2.5f);
            pieces_.push_back(p);
        }
        if (pieces_.size() > 600) pieces_.erase(pieces_.begin(), pieces_.end() - 600);
        return;
    }
    for (int i = 0; i < (hearts ? 26 : 150); ++i) {
        Piece p;
        p.kind = hearts;
        p.x = where.x; p.y = where.y;
        const float a = hearts ? roll(-2.6f, -0.5f) : roll(-2.9f, -0.2f), v = hearts ? roll(0.15f, 0.8f) : roll(0.5f, 1.7f);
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
        const float y = p.y * H + (p.kind ? p.vy * run - 0.16f * t : p.vy * run + 0.33f * t * t) * H;
        const float fade = std::min(1.0f, (p.life - t) / 0.5f), angle = p.angle + p.spin * t;
        const float grow = p.kind ? std::min(1.0f, t / 0.25f) : 1, size = p.size * H * grow;
        const float flip = p.kind ? 1 : 0.35f + 0.65f * std::abs(std::cos(t * 7 + p.angle));  // tumbling
        const float c = std::cos(angle), s = std::sin(angle);
        const int reach = int(size * 1.5f) + 1;
        const int x0 = std::max(0, int(x) - reach), x1 = std::min(W - 1, int(x) + reach), y0 = std::max(0, int(y) - reach), y1 = std::min(H - 1, int(y) + reach);
        const int k = int(fade * 256);
        if (size < 1) continue;
        if (p.kind == 2) {
            const Clappers& hands = Clapping();
            const int step = int((1 - std::abs(std::cos(t * 10 + p.size * 900))) * (Clappers::kSteps - 0.01f));  // about three claps a second
            for (int py = y0; py <= y1; ++py)
                for (int px = x0; px <= x1; ++px) {
                    const float dx = (px - x) / size, dy = (py - y) / size;
                    const Clappers::Speck* d = hands.At(dx * c + dy * s, -dx * s + dy * c, step);
                    if (!d || !d->cover) continue;
                    const int much = k * d->cover / 255;
                    uint8_t& l = frame.nv12[size_t(py) * W + px];
                    l = uint8_t(l + ((d->yuv[0] - l) * much >> 8));
                    if (!(px & 1) && !(py & 1)) {
                        uint8_t* q = &frame.nv12[size_t(W) * H + size_t(py / 2) * W + px];
                        q[0] = uint8_t(q[0] + ((d->yuv[1] - q[0]) * much >> 8));
                        q[1] = uint8_t(q[1] + ((d->yuv[2] - q[1]) * much >> 8));
                    }
                }
            continue;
        }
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

}  // namespace molecam
