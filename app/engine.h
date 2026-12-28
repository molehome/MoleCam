// Passes pictures from the webcam to the camera DLL, and only while something is watching.
#pragma once
#include <windows.h>

#include <atomic>
#include <mutex>
#include <memory>
#include <string>
#include <thread>

#include "motion.h"
#include "protocol.h"

namespace molecam {

class PipeServer;

class Engine {
public:
    ~Engine() { Stop(); }
    HRESULT Start(bool pattern);
    void Stop();

    void Pause(bool paused);
    bool Paused() const { return paused_; }
    void UseCamera(const std::wstring& id);
    std::wstring Camera() const;

    // Blur and gestures.
    void Use(const Settings& settings);
    Settings Chosen() const;
    void UsePicture(Frame picture);  // the person's own, for After::Picture
    bool HasPicture() const;
    Motion* Effects() const { return effects_ready_ ? motion_.get() : nullptr; }  // null if they could not be loaded
    bool EffectsFailed() const { return effects_failed_; }

    // The shortcut: black at once, or back. It works without the effects too, since it is for when it matters.
    void ToggleBlack();
    void ClearBlack() { black_ = false; }
    bool Black() const { return black_; }  // hidden without the help of the effects

    bool Watched() const { return watched_; }
    Status Now() const { return status_; }

private:
    void Run(PipeServer& pipe);
    void Serve(PipeServer& pipe);
    void LoadEffects();

    std::thread thread_;
    HANDLE stop_ = nullptr;
    HANDLE changed_ = nullptr;  // a setting changed, or we are stopping
    bool pattern_ = false;
    std::atomic<bool> paused_{false}, watched_{false}, stopping_{false};
    std::atomic<Status> status_{Status::Live};
    std::unique_ptr<Motion> motion_;  // made on the engine's thread, then left alone until it has stopped
    std::atomic<bool> effects_ready_{false}, effects_failed_{false}, black_{false};
    mutable std::mutex lock_;
    std::wstring camera_;
    Settings settings_;
    Frame picture_;
};

}  // namespace molecam
