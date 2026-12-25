// Stands in for source/feed.h: a moving pattern at 30 pictures a second, each stamped with the time it was drawn.
#pragma once
#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>

#include "control.h"
#include "image.h"
#include "stamp.h"

namespace wcm {

class Feed {
public:
    ~Feed() { Stop(); }
    bool Start() {
        if (fake::Setting(L"Fault") == fake::Refuses) return false;
        const DWORD shape = fake::Setting(L"Shape");
        h_ = shape == fake::Ordinary ? 1080 : shape == fake::FourByThree ? 768 : 720;
        w_ = shape == fake::FourByThree ? 1024 : h_ * 16 / 9;
        for (uint32_t i = 0; i < 2; ++i) DrawPattern(ready_[i], w_, h_, i * 10);
        if (shape == fake::Person) {  // a photograph, made ready by the test script
            FILE* f = nullptr;
            if (fopen_s(&f, "C:\\WinCamMotionTest\\person.nv12", "rb") == 0 && f) {
                fread(ready_[0].nv12.data(), 1, ready_[0].nv12.size(), f);
                fclose(f);
                ready_[1] = ready_[0];
            }
        }
        woken_ = false;
        next_ = Clock::now();
        // Lets the tests see whether the webcam's "light" is on.
        light_ = CreateFileW(L"C:\\WinCamMotionTest\\light", GENERIC_WRITE, FILE_SHARE_DELETE, nullptr, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        return true;
    }
    void Stop() {
        if (light_ != INVALID_HANDLE_VALUE) CloseHandle(light_);
        light_ = INVALID_HANDLE_VALUE;
    }
    void Wake() { woken_ = true; }

    std::shared_ptr<const Frame> Wait(uint64_t& seen, DWORD, Status& status) {
        do {
            next_ += std::chrono::microseconds(33333);
            const auto now = Clock::now();
            if (next_ < now - std::chrono::milliseconds(100)) next_ = now;  // too far behind to catch up
            Pause(next_ - now);
        } while (!woken_ && fake::Setting(L"Fault") == fake::Frozen);
        status = Status::Live;
        ++seen;
        auto frame = std::make_shared<Frame>(ready_[seen / 15 % 2]);
        WriteStamp(frame->nv12.data(), w_, h_, StampNow());
        return frame;
    }

private:
    using Clock = std::chrono::steady_clock;
    static void Pause(Clock::duration d) {
        HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        LARGE_INTEGER due;
        due.QuadPart = -std::chrono::duration_cast<std::chrono::nanoseconds>(d).count() / 100;
        if (timer && due.QuadPart < 0 && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, 1000);
        if (timer) CloseHandle(timer);
    }
    Frame ready_[2];
    uint32_t w_ = 0, h_ = 0;
    Clock::time_point next_;
    std::atomic<bool> woken_{false};
    HANDLE light_ = INVALID_HANDLE_VALUE;
};

}  // namespace wcm
