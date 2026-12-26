// Turns hand positions into gestures. Pure logic, with no pictures in it.
#pragma once
#include <optional>
#include <string>
#include <vector>

#include "geometry.h"

namespace molecam {

enum class Gesture { None, Vanish, Freeze, Confetti, Hearts };
constexpr int kGestures = 5;

struct Allowed { bool vanish = true, freeze = true, zoom = true, confetti = true, hearts = true; };

struct Read {
    Gesture fired = Gesture::None;    // set once, when a pose has been held for long enough
    Gesture holding = Gesture::None;  // the pose being held now
    float progress = 0;               // how far through the hold, 0 to 1
    Point where;                      // the middle of the pose
    bool zooming = false;
    float stretch = 1;                // hands' distance now over their distance when the pinch began
    Point zoom_from, zoom_at;         // midpoint then and now
    bool hand_raised = false;         // any hand in view
    std::vector<Hand> hands;          // where they are, so that the blur can leave them alone
};

// What shape one hand is in.
struct Shape {
    bool index, middle, ring, little, thumb;       // straight
    bool index_in, middle_in, ring_in, little_in;  // folded away
    bool pinch;
};
Shape Describe(const Hand& hand);
Gesture Pose(const std::vector<Hand>& hands, const std::optional<Face>& face, Point& where);
// What it makes of the hands, in words and numbers, for working out why a gesture is not noticed.
std::string Explain(const std::vector<Hand>& hands, const std::optional<Face>& face);

class GestureReader {
public:
    Read Update(const std::vector<Hand>& hands, const std::optional<Face>& face, double seconds, const Allowed& allowed);

private:
    Gesture pose_ = Gesture::None;
    double since_ = 0, seen_ = 0, quiet_until_ = 0;
    bool fired_ = false;
    Point start_, last_;
    float moved_ = 0;
    bool zooming_ = false;
    double pinched_ = 0, pinch_seen_ = 0;
    float zoom_start_ = 1;
    Point zoom_from_, zoom_at_;
    float stretch_ = 1;
    std::optional<Face> face_;
    double face_seen_ = -10;
};

}  // namespace molecam
