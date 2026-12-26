// Receives pictures from the tray app, on its own thread, and keeps only the newest.
#pragma once
#include <windows.h>

#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

#include "image.h"
#include "protocol.h"

namespace molecam {

class Feed {
public:
    ~Feed() { Stop(); }
    bool Start();
    void Stop();

    // Waits until a picture newer than `seen` arrives, the state changes, or the time is up.
    // Returns null when there is no live picture; `status` then says why.
    std::shared_ptr<const Frame> Wait(uint64_t& seen, DWORD milliseconds, Status& status);
    void Wake();

private:
    void Run();
    void Serve(HANDLE pipe);
    bool Read(HANDLE pipe, void* to, DWORD bytes);
    void Publish(std::shared_ptr<Frame> frame, Status status);

    std::thread thread_;
    HANDLE stop_ = nullptr;
    HANDLE io_ = nullptr;
    std::mutex lock_;
    std::condition_variable changed_;
    std::shared_ptr<Frame> newest_, spare_;
    ULONGLONG arrived_ = 0;
    Status status_ = Status::NoApp;
    uint64_t version_ = 0;
    bool woken_ = false;
};

}  // namespace molecam
