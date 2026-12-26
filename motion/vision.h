// Finds hands, the face and the outline of the person. Everything runs on this computer.
//
// The models are Google's MediaPipe hand, face and selfie models (Apache 2.0), run with ONNX Runtime. MediaPipe's own library is
// not used, because it sends usage figures to Google. The steps around the models follow its published descriptions of them.
#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "geometry.h"
#include "image.h"

namespace molecam {

// The picture at full, half, quarter and eighth size, so that shrinking it for a model does not lose thin fingers.
class Pyramid {
public:
    struct Level { uint32_t w = 0, h = 0, cw = 0, ch = 0; const uint8_t* y = nullptr; const uint8_t* uv = nullptr; std::vector<uint8_t> own_y, own_uv; };
    void Build(const Frame& frame);  // the frame must outlive this
    const Level& At(int i) const { return levels_[i]; }
    uint32_t Width() const { return levels_[0].w; }
    uint32_t Height() const { return levels_[0].h; }

private:
    Level levels_[4];
};

// A square or rectangle of the picture, possibly turned, that a model looks at.
struct Region { Point centre; float w = 0, h = 0, turn = 0; };

class Model {
public:
    Model(const std::wstring& folder, const char* name);
    ~Model();
    // Fills the input from the picture, runs, and returns one float array for each output, in the model's order.
    const std::vector<const float*>& Run(const Pyramid& picture, const Region& region, float low, float high);
    uint32_t Width() const { return w_; }
    uint32_t Height() const { return h_; }

private:
    struct Session;
    std::unique_ptr<Session> session_;
    uint32_t w_ = 0, h_ = 0;
    std::vector<float> input_;
    std::vector<const float*> outputs_;
};

class HandFinder {
public:
    explicit HandFinder(const std::wstring& models);
    std::vector<Hand> Find(const Pyramid& picture, double seconds);
    void Reset() { tracks_.clear(); }

private:
    struct Track { Region region; Hand hand; std::array<Point, 21> speed{}; double seen = 0; };
    struct Palm { Region region; Point at; float size; };
    std::vector<Palm> Palms(const Pyramid& picture, const Region& look);
    bool Read(const Pyramid& picture, const Region& region, Hand& hand);
    Model palm_, hand_;
    std::vector<Box> anchors_;
    std::vector<Track> tracks_;
    int since_search_ = 2;
};

class FaceFinder {
public:
    explicit FaceFinder(const std::wstring& models);
    // The largest face in a square as tall as the picture, centred across it at `focus`.
    std::optional<Face> Find(const Pyramid& picture, float focus);

private:
    Model face_;
    std::vector<Box> anchors_;
};

// How much of each point is person: 0 to 255, at the model's own size.
struct Mask {
    uint32_t w = 0, h = 0;
    std::vector<uint8_t> at;
    float Share() const;  // of the picture that is person
};

class PersonFinder {
public:
    explicit PersonFinder(const std::wstring& models);
    void Find(const Pyramid& picture, Mask& mask);

private:
    Model person_;
};

// Makes up what is in a hole in a picture, from what is around it. The model is LaMa (Apache 2.0). It is large, so it is loaded for
// each painting and let go again.
class RoomPainter {
public:
    static constexpr uint32_t kWidth = 512, kHeight = 288;
    explicit RoomPainter(const std::wstring& models);  // throws if the model is not there
    ~RoomPainter();
    // The picture is red, then green, then blue, 0 to 1. The hole is 1 where there is something to make up.
    bool Paint(std::vector<float>& picture, std::vector<float>& hole, std::vector<float>& filled);
    void Stop();  // from any thread: gives up as soon as it can

private:
    struct Inside;
    std::unique_ptr<Inside> inside_;
};

}  // namespace molecam
