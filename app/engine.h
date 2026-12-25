// Passes pictures from the webcam to the camera DLL, and only while something is watching.
#pragma once
#include <windows.h>

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

#include "protocol.h"

namespace wcm {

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

    bool Watched() const { return watched_; }
    Status Now() const { return status_; }

private:
    void Run(PipeServer& pipe);
    void Serve(PipeServer& pipe);

    std::thread thread_;
    HANDLE stop_ = nullptr;
    HANDLE changed_ = nullptr;  // a setting changed, or we are stopping
    bool pattern_ = false;
    std::atomic<bool> paused_{false}, watched_{false}, stopping_{false};
    std::atomic<Status> status_{Status::Live};
    mutable std::mutex lock_;
    std::wstring camera_;
};

}  // namespace wcm
