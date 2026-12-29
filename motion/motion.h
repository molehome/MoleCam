// Everything that happens to a picture between the webcam and the call.
#pragma once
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

namespace molecam {

// How the person goes, and comes back. Any of them can end in any of the below.
enum class Exit { None, Zap, Fizzle, Burrow, Plughole, Timber, Surprise };  // Surprise: a different one each time
// What others see while they are gone. All are black if they cannot be had.
enum class After { Black, Mole, Room, Picture };  // Room: without the person in it, once it has been learned. Picture: see UsePicture

struct Settings {
    bool blur = true;
    bool gestures = false;
    Exit exit = Exit::Zap;
    After after = After::Black;
    bool explain = false;   // say what is made of the hands, in Report::seen
    Allowed allowed;
};

// For the person at the desk only. Never drawn into the picture.
struct Report {
    bool vanished = false, frozen = false;
    bool empty = false;      // vanished, and others see an empty room
    Exit exit = Exit::Zap;   // how they went, the last time: never Surprise
    After sees = After::Black;  // while vanished: what others see, as it turned out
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
    void UsePicture(Frame picture);  // the person's own, for After::Picture. An empty one takes it away
    void ToggleVanish(bool at_once = false);  // at_once: no animation, always to black, and no gesture can undo it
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
    // Part of the way out: 0 is all there, 1 is gone.
    void Part(Frame& frame, float gone, double now, const Settings& settings);
    // Each draws what is left of the person, from live_ and body_, over what is behind them, which is already in the frame.
    void Zap(Frame& frame, float gone, double now);
    void Fizzle(Frame& frame, float gone, double now);
    void Burrow(Frame& frame, float gone, double now);
    void Plughole(Frame& frame, float gone);
    void Timber(Frame& frame, float gone);
    struct Extent { float mid, left, right, top, low; };
    Extent Where(const Plane& body, uint32_t W, uint32_t H) const;  // in points of the picture
    const Plane& Person();   // wherever they might be, at a quarter of the picture's size
    bool Clear(Frame& frame, bool blur);  // takes them out of the picture. False if that cannot be trusted
    void Hide(Frame& frame, double now, After after);
    const Frame* Card(After after, uint32_t w, uint32_t h);  // null for black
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
    bool dark_ = false;    // coming back from that, so from black
    bool leaving_ = false, arriving_ = false;  // part way through an animation
    double moving_at_ = 0, hidden_at_ = -10;
    bool empty_ = false, lit_ = false;  // gone, but for the room; and an animation that ends that way
    Exit exit_ = Exit::Zap;             // the one in use, or used last: never Surprise
    std::vector<uint8_t> live_;         // the picture before they were taken out
    Plane body_;                        // where they are in it
    Frame cut_;                         // Timber's cut-out, and its shape. Dropped as soon as it has fallen
    Plane cut_body_;
    bool room_said_ = false;
    double learned_at_ = -10;
    Room room_;
    Plane person_;
    Frame plate_, card_, mole_, own_;  // card_ is one of the other two at the size of the picture
    After card_is_ = After::Black;
    bool mole_read_ = false;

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
    std::optional<Frame> new_picture_;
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
