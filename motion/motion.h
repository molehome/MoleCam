// Everything that happens to a picture between the webcam and the call.
#pragma once
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>

#include "gestures.h"
#include "raster.h"
#include "room.h"
#include "vision.h"

namespace wcm {

struct Settings {
    bool blur = true;
    bool gestures = false;
    Allowed allowed;
};

// For the person at the desk only. Never drawn into the picture.
struct Report {
    bool vanished = false, frozen = false, scanning = false;
    float zoom = 1;
    int room_photos = 0;
    std::string note;        // the latest message
    uint64_t note_id = 0;    // changes with each message
    bool beep = false;       // the latest message deserves a sound
    float track_ms = 0, picture_ms = 0;
};

class Motion {
public:
    // Loads the models. Throws if they are missing or broken.
    explicit Motion(const std::wstring& models, unsigned helpers = 3, bool in_step = false);
    ~Motion();

    void Process(Frame& frame, double seconds);  // changes the picture in place

    // From any thread.
    void Use(const Settings& settings);
    void ToggleVanish();
    void ToggleFreeze();
    void Reset();  // back to an ordinary live picture
    void Scan(bool on);
    void ForgetRoom();
    Report Now() const;
    bool WantsWebcam() const;  // scanning needs the webcam even when no app is watching

private:
    enum class Presence { Here, Leaving, Gone, Returning };
    struct Past { Frame frame; Plane alpha; double at; bool hand; };
    struct Piece { float x, y, vx, vy, spin, angle, size, born, life; uint8_t kind, yuv[3]; };

    void Track();  // the tracking thread
    void Follow(const Frame& frame, double seconds);
    void Act(const Read& read, double now);
    void Commands(double now);
    void Vanish(const Frame& frame, double now);
    void FindOutline(double now);
    void Blur(Frame& frame, const Plane& alpha, bool still);
    void Dissolve(Frame& frame, float gone);
    void Zoom(Frame& frame);
    void Burst(Gesture kind, Point where, double now);
    void DrawPieces(Frame& frame, double now);
    void Say(const std::string& note, bool beep = false);

    Crew crew_;
    PersonFinder people_;
    Pyramid small_;
    Mask mask_;
    Outline outline_;
    bool outline_ok_ = false, outline_fresh_ = false;
    std::vector<float> scratch_;

    Room room_;
    Scanner scanner_;
    Presence presence_ = Presence::Here;
    double changed_ = 0;
    Frame empty_;             // the room without the person, made as they vanish
    Frame empty_done_;        // the same, blurred if need be
    bool empty_blurred_ = false, empty_ready_ = false;
    uint32_t noise_ = 1;

    bool frozen_ = false, thaw_wanted_ = false;
    double freeze_at_ = -10, thaw_wanted_at_ = 0;
    Frame ice_, ice_done_;
    Plane ice_alpha_;
    bool ice_ready_ = false, ice_blurred_ = false;
    std::deque<Past> past_;

    float zoom_ = 1, zoom_want_ = 1, zoom_base_ = 1;
    Point look_{0.5f, 0.5f}, look_want_{0.5f, 0.5f}, look_base_{0.5f, 0.5f};
    bool zooming_ = false;
    double last_ = 0;
    std::vector<uint8_t> spare_;

    std::vector<Piece> pieces_;
    std::minstd_rand chance_{7};

    // Shared with other threads.
    mutable std::mutex lock_;
    Settings settings_;
    Report report_;
    bool want_vanish_ = false, want_freeze_ = false, want_reset_ = false, want_forget_ = false;
    std::optional<bool> want_scan_;

    // Tracking.
    HandFinder hands_;
    FaceFinder faces_;
    Pyramid track_small_;
    GestureReader reader_;
    const bool in_step_;
    std::thread tracker_;
    std::mutex track_lock_;
    std::condition_variable track_wake_;
    Frame track_frame_;
    double track_at_ = 0;
    bool track_ready_ = false, closing_ = false;
    std::vector<std::pair<Read, double>> reads_;
};

}  // namespace wcm
