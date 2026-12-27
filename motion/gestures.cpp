#include "gestures.h"

#include <cstdio>

namespace molecam {
namespace {

struct Finger { float line, reach; };  // 1 when straight, and how far the tip is out compared with the middle joint

Finger Measure(const Hand& h, int knuckle) {
    const Point a = h.at[knuckle + 1] - h.at[knuckle], b = h.at[knuckle + 3] - h.at[knuckle + 1];
    return {Dot(a, b) / (Length(a) * Length(b) + 1e-3f), Distance(h.at[knuckle + 3], h.at[Wrist]) / (Distance(h.at[knuckle + 1], h.at[Wrist]) + 1e-3f)};
}
bool Straight(Finger f) { return f.line > 0.8f && f.reach > 1.12f; }
bool Folded(Finger f) { return f.reach < 0.95f || f.line < 0; }

// How long each pose must be held. Longer for the ones that people make by accident.
double Hold(Gesture g) {
    switch (g) {
        case Gesture::Vanish: return 0.5;
        case Gesture::Confetti: return 0.7;
        case Gesture::Hearts: return 0.5;
        default: return 1e9;
    }
}

// Distances between fingertips, in palm lengths.
constexpr float kPinch = 0.36f, kHeart = 0.65f, kThumbClear = 0.4f;

// Claps, in palm lengths and seconds. The palms must come this near, from at least this much further away.
constexpr float kMeet = 1.05f, kSwing = 0.45f, kUnseen = 0.7f;
constexpr double kSlowest = 0.8, kFastest = 0.1;  // between one clap and the next
constexpr int kApplause = 3;                      // claps in a row. One or two are not applause

constexpr double kFlicker = 0.2;  // a pose may be lost for this long without starting again

}  // namespace

Shape Describe(const Hand& h) {
    const Finger i = Measure(h, IndexKnuckle), m = Measure(h, MiddleKnuckle), r = Measure(h, RingKnuckle), l = Measure(h, LittleKnuckle);
    const float size = h.Size();
    const Point a = h.at[ThumbMiddle] - h.at[ThumbKnuckle], b = h.at[ThumbTip] - h.at[ThumbMiddle];
    const bool thumb = Dot(a, b) / (Length(a) * Length(b) + 1e-3f) > 0.8f && Distance(h.at[ThumbTip], h.at[LittleKnuckle]) > Distance(h.at[ThumbKnuckle], h.at[LittleKnuckle]) * 1.1f;
    return {Straight(i), Straight(m), Straight(r), Straight(l), thumb, Folded(i), Folded(m), Folded(r), Folded(l),
            // In a fist the thumb rests on the finger too, but there the fingertip is tucked in.
            Distance(h.at[ThumbTip], h.at[IndexTip]) < kPinch * size && i.reach > 0.82f};
}

Gesture Pose(const std::vector<Hand>& hands, const std::optional<Face>& face, Point& where) {
    // Both hands making a heart: index tips together, thumb tips together below them.
    if (hands.size() == 2) {
        const auto &a = hands[0].at, &b = hands[1].at;
        const float size = (hands[0].Size() + hands[1].Size()) / 2;
        const Point top = (a[IndexTip] + b[IndexTip]) * 0.5f, low = (a[ThumbTip] + b[ThumbTip]) * 0.5f;
        if (Distance(a[IndexTip], b[IndexTip]) < kHeart * size && Distance(a[ThumbTip], b[ThumbTip]) < kHeart * size &&
            low.y - top.y > 0.3f * size && Distance(a[Wrist], b[Wrist]) > 0.6f * size &&
            (a[IndexMiddle] + b[IndexMiddle]).y * 0.5f - top.y < 0.3f * size) {  // in a heart the fingertips curve over. In prayer they point up
            where = (top + low) * 0.5f;
            return Gesture::Hearts;
        }
    }
    for (const Hand& h : hands) {
        const Shape s = Describe(h);
        const float size = h.Size();
        const auto& p = h.at;
        // Two fingers touching the temple or forehead. Many people spread them a little.
        if (face && s.index && s.middle && s.ring_in && s.little_in && Distance(p[IndexTip], p[MiddleTip]) < 0.7f * size) {
            const Point tip = (p[IndexTip] + p[MiddleTip]) * 0.5f;
            const int side = Distance(tip, face->eye[1]) < Distance(tip, face->eye[0]);
            const Point off = (tip - (face->eye[side] + face->ear[side]) * 0.5f) * (1 / face->box.w);
            if (std::abs(off.x) < 0.38f && off.y > -0.62f && off.y < 0.12f && p[Wrist].y > tip.y) {
                where = tip;
                return Gesture::Vanish;
            }
        }
        // Thumb up, the rest folded, and the thumb well clear of the fist. One finger may be hard to see. The further out the thumb,
        // the more it may lean.
        const float highest = std::min({p[IndexKnuckle].y, p[IndexMiddle].y, p[MiddleMiddle].y});
        const Point thumb = p[ThumbTip] - p[ThumbKnuckle];
        if (s.index_in + s.middle_in + s.ring_in + s.little_in >= 3 && !s.index && !s.middle && !s.ring && !s.little &&
            highest - p[ThumbTip].y > kThumbClear * size && -thumb.y > (highest - p[ThumbTip].y > 0.55f * size ? 0.5f : 0.72f) * Length(thumb)) {
            where = p[ThumbTip];
            return Gesture::Confetti;
        }
    }
    return Gesture::None;
}

std::string Explain(const std::vector<Hand>& hands, const std::optional<Face>& face) {
    if (hands.empty()) return "No hands seen";
    static const char* const names[kGestures] = {"no gesture", "VANISH", "CONFETTI", "HEART", "APPLAUSE"};
    Point where;
    char part[160];
    std::string out = hands.size() == 1 ? "1 hand" : "2 hands";
    out += std::string(": ") + names[int(Pose(hands, face, where))];
    for (const Hand& h : hands) {
        const Shape s = Describe(h);
        const auto finger = [](bool straight, bool folded) { return straight ? 'I' : folded ? '.' : '?'; };
        const float highest = std::min({h.at[IndexKnuckle].y, h.at[IndexMiddle].y, h.at[MiddleMiddle].y});
        std::snprintf(part, sizeof part, " | fingers %c%c%c%c, thumb up %.2f of %.2f, pinch %.2f of %.2f", finger(s.index, s.index_in), finger(s.middle, s.middle_in),
                      finger(s.ring, s.ring_in), finger(s.little, s.little_in), (highest - h.at[ThumbTip].y) / h.Size(), kThumbClear,
                      Distance(h.at[ThumbTip], h.at[IndexTip]) / h.Size(), kPinch);
        out += part;
    }
    if (hands.size() == 2) {
        const float size = (hands[0].Size() + hands[1].Size()) / 2;
        std::snprintf(part, sizeof part, " | heart: tips %.2f, thumbs %.2f of %.2f", Distance(hands[0].at[IndexTip], hands[1].at[IndexTip]) / size,
                      Distance(hands[0].at[ThumbTip], hands[1].at[ThumbTip]) / size, kHeart);
        out += part;
    }
    return out;
}

int ClapCounter::Update(const std::vector<Hand>& hands, double now) {
    bool lands = false;
    if (now - both_seen_ > kSlowest) { parted_ = false; widest_ = 0; narrowest_ = 1e9f; }
    if (hands.size() == 2) {
        const Point a = hands[0].Palm(), b = hands[1].Palm();
        size_ = (hands[0].Size() + hands[1].Size()) / 2;
        middle_ = (a + b) * 0.5f;
        const float before = gap_, gap = Distance(a, b) / size_, speed = speed_, since = float(now - both_seen_);
        gap_ = gap;
        speed_ = since < 0.2f ? (before - gap) / std::max(since, 0.001f) : 0;
        both_seen_ = now;
        if (parted_) {
            widest_ = std::max(widest_, gap_);
            lands = gap < kMeet && gap < widest_ - kSwing;
            // Quick hands can meet between two pictures. Then they were closing fast in one, and are opening in the next.
            lands |= speed_ < 0 && speed > 0 && before < widest_ - kSwing && (before + gap - speed * since) / 2 < kUnseen;
        } else {
            narrowest_ = std::min(narrowest_, gap_);
            if (gap_ > narrowest_ + kSwing || gap_ > kMeet + kSwing) { parted_ = true; widest_ = gap_; }
        }
    } else if (parted_ && now - both_seen_ < 0.3) {
        // Lost while closing in: they meet if they carry on as they were. If one is still seen, it may show it by having moved to the middle
        // instead. A hand that keeps still while the other comes and goes, at the edge of the picture for example, is not clapping.
        lands = speed_ > 0 && gap_ - speed_ * float(now - both_seen_) < kUnseen;
        lands |= hands.size() == 1 && gap_ < 2 && Distance(hands[0].Palm(), middle_) < std::max(0.35f, gap_ / 2 - 0.2f) * size_;
    }
    if (!lands) return 0;
    parted_ = false;
    narrowest_ = hands.size() == 2 ? gap_ : 0.4f;
    const double since = now - landed_;
    if (since < kFastest) return 0;
    if (since > kSlowest || Distance(middle_, first_) > 1.5f * size_) { claps_ = 0; first_ = middle_; }
    landed_ = now;
    return ++claps_;
}

std::string ClapCounter::Explain() const {
    char part[80];
    std::snprintf(part, sizeof part, " | palms %.2f apart (meet at %.2f), %d claps of %d", gap_, kMeet, claps_, kApplause);
    return part;
}

Read GestureReader::Update(const std::vector<Hand>& hands, const std::optional<Face>& face, double now, const Allowed& allowed) {
    Read out;
    out.hands = hands;
    // A hand at the temple often hides the face from the detector, so remember it for a moment.
    if (face) { face_ = face; face_seen_ = now; }
    else if (now - face_seen_ > 1.0) face_.reset();

    // Pinching with both hands and pulling apart zooms in; pushing together zooms out.
    const bool both = allowed.zoom && hands.size() == 2 && Describe(hands[0]).pinch && Describe(hands[1]).pinch;
    if (both) {
        const auto grip = [](const Hand& h) { return (h.at[ThumbTip] + h.at[IndexTip]) * 0.5f; };
        const Point a = grip(hands[0]), b = grip(hands[1]);
        const float apart = std::max(Distance(a, b), 1.0f), size = (hands[0].Size() + hands[1].Size()) / 2;
        if (!pinched_) pinched_ = now;
        pinch_seen_ = now;
        // Fingertips that nearly touch are a heart being made, not a zoom.
        if (!zooming_ && now - pinched_ > 0.25 && apart > 0.8f * size) { zooming_ = true; zoom_start_ = apart; zoom_from_ = (a + b) * 0.5f; }
        if (zooming_) { stretch_ = apart / zoom_start_; zoom_at_ = (a + b) * 0.5f; }
    } else if (now - pinch_seen_ > 0.15) {
        if (zooming_) quiet_until_ = now + 0.6;
        zooming_ = false;
        pinched_ = 0;
        stretch_ = 1;
    }
    out.zooming = zooming_;
    out.stretch = stretch_;
    out.zoom_from = zoom_from_;
    out.zoom_at = zoom_at_;

    const int claps = allowed.applause && !zooming_ ? claps_.Update(hands, now) : (claps_.Reset(), 0);
    if (claps >= kApplause && (claps > kApplause || now >= quiet_until_)) {
        out.fired = Gesture::Applause;
        out.more = claps > kApplause;
        out.where = claps_.Where();
        // Hands on their way together or apart can look like something else for a moment.
        pose_ = Gesture::None;
        quiet_until_ = now + 0.6;
        return out;
    }

    Point where;
    Gesture pose = zooming_ ? Gesture::None : Pose(hands, face_, where);
    if ((pose == Gesture::Vanish && !allowed.vanish) ||
        (pose == Gesture::Confetti && !allowed.confetti) || (pose == Gesture::Hearts && !allowed.hearts)) pose = Gesture::None;

    if (pose != Gesture::None && pose == pose_) {
        // It has to be held still.
        const float size = hands.empty() ? 1 : hands[0].Size();
        moved_ = std::max(moved_ * 0.97f, Distance(where, start_) / size);
        if (moved_ > 0.8f && !fired_) { start_ = where; since_ = now; moved_ = 0; }
        last_ = where;
        seen_ = now;
    } else if (pose != Gesture::None && (pose_ == Gesture::None || now - seen_ > kFlicker)) {
        pose_ = pose;
        since_ = seen_ = now;
        start_ = last_ = where;
        moved_ = 0;
        fired_ = false;
    } else if (pose_ != Gesture::None && now - seen_ > (fired_ ? 0.5 : kFlicker)) {
        pose_ = Gesture::None;
        fired_ = false;
    }
    if (pose_ == Gesture::None) return out;
    out.where = last_;
    if (fired_ || now < quiet_until_) return out;
    out.holding = pose_;
    out.progress = float(std::min(1.0, (now - since_) / Hold(pose_)));
    if (now - since_ >= Hold(pose_) && seen_ == now) {
        out.fired = pose_;
        fired_ = true;
        quiet_until_ = now + 1.0;
    }
    return out;
}

}  // namespace molecam
