#include "engine.h"

#include <mfapi.h>

#include <memory>

#include "log.h"
#include "pipe_server.h"
#include "webcam.h"

namespace wcm {

HRESULT Engine::Start(bool pattern) {
    pattern_ = pattern;
    stop_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    changed_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!stop_ || !changed_) return HRESULT_FROM_WIN32(GetLastError());
    auto pipe = std::make_unique<PipeServer>(stop_);
    const HRESULT hr = pipe->Open();
    if (FAILED(hr)) return hr;
    thread_ = std::thread([this, pipe = std::move(pipe)] { Run(*pipe); });
    return S_OK;
}

void Engine::Stop() {
    stopping_ = true;
    if (stop_) SetEvent(stop_);
    if (changed_) SetEvent(changed_);
    if (thread_.joinable()) thread_.join();
    if (stop_) CloseHandle(stop_);
    if (changed_) CloseHandle(changed_);
    stop_ = changed_ = nullptr;
}

void Engine::Pause(bool paused) {
    paused_ = paused;
    SetEvent(changed_);
}

void Engine::UseCamera(const std::wstring& id) {
    { std::lock_guard hold(lock_); camera_ = id; }
    if (changed_) SetEvent(changed_);
}

std::wstring Engine::Camera() const {
    std::lock_guard hold(lock_);
    return camera_;
}

void Engine::Run(PipeServer& pipe) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    MFStartup(MF_VERSION);
    while (pipe.WaitForViewer()) {
        Log(L"An app started watching");
        watched_ = true;
        try { Serve(pipe); } catch (const std::exception&) { Log(L"Out of memory while sending pictures"); }
        watched_ = false;
        status_ = Status::Live;
        pipe.Disconnect();
        Log(L"Nobody is watching; webcam released");
    }
    MFShutdown();
    CoUninitialize();
}

void Engine::Serve(PipeServer& pipe) {
    std::unique_ptr<PictureSource> source;  // closing it turns the webcam light off
    std::wstring open_id;
    Frame frame;
    bool share = false;  // tried when another app has the webcam to itself
    const auto tell = [&](Status s) { status_ = s; return pipe.Send(s); };

    if (!tell(Status::Starting)) return;
    while (!stopping_) {
        if (paused_) {
            source.reset();
            // Repeating it is how we notice that the viewer has gone.
            if (!tell(Status::Paused)) return;
            WaitForSingleObject(changed_, 500);
            continue;
        }
        const std::wstring wanted = Camera();
        if (source && wanted != open_id) source.reset();
        if (!source) {
            if (!tell(Status::Starting)) return;
            open_id = wanted;
            source = pattern_ ? MakePattern() : MakeWebcam(wanted, share);
            const Status opened = source->Open();
            if (opened != Status::Live) {
                source.reset();
                share = opened == Status::CameraBusy && !share;
                if (!tell(opened)) return;
                WaitForSingleObject(changed_, 1000);
                continue;
            }
        }
        const Status got = source->Next(frame, changed_);
        if (got == Status::Live) {
            if (paused_) continue;  // paused while this one was on its way
            ++frame.sequence;
            status_ = Status::Live;
            if (!pipe.Send(frame)) return;
        } else if (got != Status::Starting) {
            source.reset();
            share = got == Status::CameraBusy && !share;
            if (share) continue;  // at once: this is not a fault
            if (!tell(got)) return;
            WaitForSingleObject(changed_, 1000);
        }
    }
}

}  // namespace wcm
