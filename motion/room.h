// Photos of the empty room, and filling in what is behind a person from the best of them.
#pragma once
#include <string>
#include <vector>

#include "raster.h"
#include "vision.h"

namespace wcm {

// The person's outline at a quarter of the picture's size, 0 to 1, with edges that follow the picture.
struct Outline { Plane at; };

class Room {
public:
    static constexpr size_t kMost = 8;
    void Add(const Frame& photo);  // replaces the photo it most resembles, if it is nearly the same or there are too many
    void Forget() { photos_.clear(); }
    size_t Count() const { return photos_.size(); }

    enum class Fit { Good, NoPhoto, WrongSize, Moved };
    // Makes a picture of the room as it is now, without the person. `used` is the photo chosen.
    Fit Fill(const Frame& now, const Pyramid& small, const Outline& person, Crew& crew, Frame& out, int& used) const;

private:
    struct Photo { Frame full; Plane luma, detail; };
    static void Prepare(const Pyramid& p, Plane& luma, Plane& detail);
    std::vector<Photo> photos_;
};

// Watches for the picture to be empty and still, then takes the photo.
class Scanner {
public:
    void Start(double now) { *this = {}; on_ = true; began_ = now; }
    void Stop() { on_ = false; }
    bool On() const { return on_; }
    enum class Step { Off, WaitingToLeave, WaitingForStill, Taken, GaveUp };
    Step Update(const Frame& frame, const Pyramid& small, float person_share, double now, Frame& photo);

private:
    bool on_ = false, armed_ = true;
    double began_ = 0, empty_ = 0;
    std::vector<uint8_t> last_;
    std::vector<uint32_t> sum_;
    int summed_ = 0;
};

}  // namespace wcm
