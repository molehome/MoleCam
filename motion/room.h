// The room without the person in it. It is learned while they are in it, so there is nothing to set up.
//
// Whatever they do not cover is remembered, a shrunk cell at a time, once it has held still. What is always behind them is painted by
// a model (LaMa), on this computer. All of it is kept in memory only, and forgotten when the call ends.
#pragma once
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "raster.h"
#include "vision.h"

namespace molecam {

class Room {
public:
    Room(const std::wstring& models, bool in_step);  // in_step: paint before returning, for tests
    ~Room();

    static constexpr double kEvery = 0.15;  // how often to call Learn, in seconds
    // `person` is at a quarter of the picture's size, and above 0 wherever they might be.
    void Learn(const Frame& frame, const Pyramid& shrunk, const Plane& person);
    void Forget();
    bool Ready(uint32_t w, uint32_t h) const { return ready_ && now_.width == w && now_.height == h; }
    bool Broken() const { return broken_; }  // the model is missing or will not run

    // The picture as it is now, with the room in place of the person. False if that cannot be trusted.
    bool Empty(const Frame& frame, const Pyramid& shrunk, const Plane& person, Crew& crew, Frame& out);

private:
    struct Job;
    void Start(uint32_t w, uint32_t h);
    void FindLight(const Pyramid& shrunk, const Plane& cover);
    float Off(const Pyramid& shrunk, uint32_t x, uint32_t y) const;  // how far the picture is from the room, the light allowed for
    void Write(const Frame& frame, uint32_t x, uint32_t y);
    void Paint();
    void Take();

    const std::wstring folder_;
    const bool in_step_;
    Frame now_;                  // the room, in the light of when it was first seen
    Plane luma_, blue_, red_;    // the same at a quarter of its size, for comparing
    Plane light_, light_u_, light_v_;  // what to add for the light of the moment, at an eighth
    std::vector<uint8_t> known_, was_, still_, last_;  // for each quarter-size cell: seen empty, ever covered, how long it has held still
    std::vector<uint8_t> age_;
    Plane held_;
    int samples_ = 0, since_paint_ = 0, moved_ = 0;
    size_t hidden_ = 0, painted_ = 0;  // cells never seen: now, and when last painted
    bool ready_ = false, broken_ = false;
    std::vector<float> scratch_;
    std::unique_ptr<Job> job_;
};

}  // namespace molecam
