// Everything that happens to a picture between the webcam and the call.
#pragma once
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <thread>

#include "gestures.h"
#include "raster.h"
#include "room.h"
#include "vision.h"

namespace molecam {

struct Settings {
    bool blur = true;
    bool gestures = false;
    bool zap = true;        // dissolve before vanishing, rather than going at once
    bool card = false;      // while vanished, show a mole at its molehill instead of black
    bool room = false;      // while vanished, leave the room without the person in it. Black until it has been learned
    bool explain = false;   // say what is made of the hands, in Report::seen
    Allowed allowed;
};

// For the person at the desk only. Never drawn into the picture.
struct Report {
    bool vanished = false, frozen = false;
    bool empty = false;      // vanished, and others see an empty room
    float zoom = 1;
    int parties = 0;         // bursts of confetti, hearts or clapping hands so far
    std::string note;        // the latest message
    uint64_t note_id = 0;    // changes with each message
    std::string seen;        // with Settings::explain: numbers about the hands, never a picture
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
    void ToggleVanish(bool at_once = false);  // at_once: no zap, and no gesture can undo it
    void ToggleFreeze();
    void Reset();  // back to an ordinary live picture
    void Celebrate(Gesture kind);     // confetti, hearts or clapping hands, without the gesture
    void Pretend(const Read& read);   // for tests: as if this had been seen, in fractions of the picture
    Report Now() const;

    // From the thread that calls Process.
    void Forget();  // drops earlier pictures: the webcam was closed, so they no longer show how things are
    void Leave();   // the call has ended. A freeze becomes black: neither an old picture nor a live one may open the next call

private:
    struct Piece { float x, y, vx, vy, spin, angle, size, born, life; uint8_t kind, yuv[3]; };

    void Track();  // the tracking thread
    void Follow(const Frame& frame, double seconds);
    void Act(const Read& read, double now);
    void FindOutline(double now);
    void Blur(Frame& frame, const Plane& alpha, bool keep = true);  // keep: the person stays, sharp
    void Zap(Frame& frame, float gone, double now, bool blur);
    const Plane& Person();   // wherever they might be, at a quarter of the picture's size
    bool Clear(Frame& frame, bool blur);  // takes them out of the picture. False if that cannot be trusted
    void Fizzle(Frame& frame, float gone, double now, bool blur);
    void Hide(Frame& frame, double now, bool card);
    bool FitCard(uint32_t w, uint32_t h);
    void Zoom(Frame& frame);
    void Burst(Gesture kind, Point where, double now, bool more = false);
    void DrawPieces(Frame& frame, double now);
    void Tell(double began);
    void Say(const std::string& note);

    const std::wstring folder_;
    Crew crew_;
    PersonFinder people_;
    Pyramid small_;
    Mask mask_;
    Plane outline_;  // the person, 0 to 1, at a quarter of the picture's size, with edges that follow the picture
    bool outline_ok_ = false, outline_fresh_ = false;
    std::vector<float> scratch_;

    uint32_t width_ = 0, height_ = 0;
    bool vanished_ = false;
    bool firmly_ = false;  // with the shortcut, so a gesture, which can happen by accident, does not bring the person back
    bool leaving_ = false, arriving_ = false;  // part way through a zap
    double zap_at_ = 0, hidden_at_ = -10;
    bool empty_ = false, fizz_ = false;  // gone, but for the room; and a zap that ends that way
    bool room_said_ = false;
    double learned_at_ = -10;
    Room room_;
    Plane person_;
    Frame plate_, card_, card_full_;  // card_ is card_full_ at the size of the picture
    bool card_read_ = false;

    bool frozen_ = false;
    double freeze_at_ = -10;
    Frame ice_, ice_done_;
    Plane ice_alpha_;
    bool ice_ready_ = false, ice_blurred_ = false;

    float zoom_ = 1, zoom_want_ = 1, zoom_base_ = 1;
    Point look_{0.5f, 0.5f}, look_want_{0.5f, 0.5f}, look_base_{0.5f, 0.5f};
    bool zooming_ = false;
    double last_ = 0;
    std::vector<uint8_t> spare_;

    std::vector<Hand> hands_seen_;
    double hands_at_ = -10;

    std::vector<Piece> pieces_;
    std::minstd_rand chance_{7};

    // Shared with other threads.
    mutable std::mutex lock_;
    Settings settings_;
    Report report_;
    bool want_vanish_ = false, want_black_ = false, want_freeze_ = false, want_reset_ = false;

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
    std::vector<Read> asked_;
};

}  // namespace molecam
