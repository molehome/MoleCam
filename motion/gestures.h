// Turns hand positions into gestures. Pure logic, with no pictures in it.
#pragma once
#include <optional>
#include <string>
#include <vector>

#include "geometry.h"

namespace molecam {

enum class Gesture { None, Vanish, Confetti, Hearts, Applause };
constexpr int kGestures = 5;

struct Allowed { bool vanish = true, zoom = true, confetti = true, hearts = true, applause = true; };

struct Read {
    Gesture fired = Gesture::None;    // set once, when a pose has been held for long enough
    Gesture holding = Gesture::None;  // the pose being held now
    bool more = false;                // with Applause: another clap of the same applause
    float progress = 0;               // how far through the hold, 0 to 1
    Point where;                      // the middle of the pose
    bool zooming = false;
    float stretch = 1;                // hands' distance now over their distance when the pinch began
    Point zoom_from, zoom_at;         // midpoint then and now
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

// Counts claps. Every other gesture is a pose held still, and this one is a movement. When palms meet, one hand hides the other, so
// two hands that close in and are then lost count as meeting, as long as they come apart again.
class ClapCounter {
public:
    // How many claps in a row, on the picture in which one lands. Otherwise 0.
    int Update(const std::vector<Hand>& hands, double seconds);
    void Reset() { *this = {}; }
    Point Where() const { return middle_; }
    float Size() const { return size_; }
    std::string Explain() const;

private:
    bool parted_ = false;
    float gap_ = 0, widest_ = 0, narrowest_ = 0;  // between the palms, in palm lengths
    float speed_ = 0;  // how fast they are closing, a second
    float size_ = 1;
    Point middle_, first_;
    double both_seen_ = -10, landed_ = -10;
    int claps_ = 0;
};

class GestureReader {
public:
    Read Update(const std::vector<Hand>& hands, const std::optional<Face>& face, double seconds, const Allowed& allowed);
    std::string Claps() const { return claps_.Explain(); }

private:
    ClapCounter claps_;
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
