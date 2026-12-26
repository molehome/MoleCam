#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace molecam {

struct Point {
    float x = 0, y = 0;
    Point operator+(Point o) const { return {x + o.x, y + o.y}; }
    Point operator-(Point o) const { return {x - o.x, y - o.y}; }
    Point operator*(float k) const { return {x * k, y * k}; }
};
inline float Length(Point p) { return std::hypot(p.x, p.y); }
inline float Distance(Point a, Point b) { return Length(a - b); }
inline float Dot(Point a, Point b) { return a.x * b.x + a.y * b.y; }

struct Box {
    float x = 0, y = 0, w = 0, h = 0;
    Point Centre() const { return {x + w / 2, y + h / 2}; }
};
inline float Overlap(const Box& a, const Box& b) {  // shared area over total area
    const float w = std::min(a.x + a.w, b.x + b.w) - std::max(a.x, b.x), h = std::min(a.y + a.h, b.y + b.h) - std::max(a.y, b.y);
    if (w <= 0 || h <= 0) return 0;
    return w * h / (a.w * a.h + b.w * b.h - w * h);
}

// The 21 points of a hand, in the order the model gives them.
enum Joint { Wrist, ThumbBase, ThumbKnuckle, ThumbMiddle, ThumbTip, IndexKnuckle, IndexMiddle, IndexTop, IndexTip, MiddleKnuckle,
             MiddleMiddle, MiddleTop, MiddleTip, RingKnuckle, RingMiddle, RingTop, RingTip, LittleKnuckle, LittleMiddle, LittleTop, LittleTip };

struct Hand {
    std::array<Point, 21> at{};  // in pixels of the picture
    float score = 0;
    // The length of the palm: the ruler for every distance in a gesture, so that it works near or far from the webcam.
    float Size() const { return std::max({Distance(at[Wrist], at[MiddleKnuckle]), Distance(at[IndexKnuckle], at[LittleKnuckle]) * 1.3f, 1.0f}); }
    Point Palm() const { return (at[Wrist] + at[IndexKnuckle] + at[LittleKnuckle]) * (1.0f / 3); }
};

struct Face {
    Box box;
    Point eye[2], nose, mouth, ear[2];  // [0] is on the left of the picture
    float score = 0;
};

}  // namespace molecam
