#include "engine.h"

#include <mfapi.h>

#include <algorithm>
#include <chrono>
#include <memory>

#include "log.h"
#include "pipe_server.h"
#include "webcam.h"

namespace molecam {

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

void Engine::Use(const Settings& settings) {
    std::lock_guard hold(lock_);
    settings_ = settings;
    if (effects_ready_) motion_->Use(settings);
}

Settings Engine::Chosen() const {
    std::lock_guard hold(lock_);
    return settings_;
}

void Engine::UsePicture(Frame picture) {
    std::lock_guard hold(lock_);
    picture_ = std::move(picture);
    if (effects_ready_) motion_->UsePicture(picture_);
}

bool Engine::HasPicture() const {
    std::lock_guard hold(lock_);
    return !picture_.nv12.empty();
}

void Engine::ToggleBlack() {
    std::lock_guard hold(lock_);
    if (effects_ready_) motion_->ToggleVanish(true);
    else black_ = !black_;
}

void Engine::LoadEffects() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring folder = path;
    folder.resize(folder.find_last_of(L'\\'));
    // By its full path, because Windows has an older file of the same name.
    if (!LoadLibraryExW((folder + L"\\onnxruntime.dll").c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32)) {
        Log(L"Effects are off: onnxruntime.dll would not load (%lu)", GetLastError());
        effects_failed_ = true;
        return;
    }
    const auto began = GetTickCount64();
    try {
        const unsigned cores = std::thread::hardware_concurrency();
        motion_ = std::make_unique<Motion>(folder + L"\\models", cores > 4 ? 3 : cores > 2 ? 2 : 1);
        std::lock_guard hold(lock_);
        motion_->Use(settings_);
        motion_->UsePicture(picture_);
        if (black_.exchange(false)) motion_->ToggleVanish(true);  // asked for while they were loading
        effects_ready_ = true;
        Log(L"Effects ready in %llu ms", GetTickCount64() - began);
    } catch (const std::exception& e) {
        Log(L"Effects are off: %hs", e.what());
        effects_failed_ = true;
    }
}

void Engine::Run(PipeServer& pipe) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    MFStartup(MF_VERSION);
    LoadEffects();
    while (pipe.WaitForViewer()) {
        Log(L"An app started watching");
        watched_ = true;
        try { Serve(pipe); } catch (const std::exception&) { Log(L"Out of memory while sending pictures"); }
        watched_ = false;
        if (effects_ready_) {
            motion_->Leave();
            const Report r = motion_->Now();
            if (r.picture_ms > 0) Log(L"Effects took %.1f ms a picture, and finding hands %.1f ms", r.picture_ms, r.track_ms);
        }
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
    bool failed = false;  // the last try did, and its card is still up
    const auto tell = [&](Status s) { status_ = s; return pipe.Send(s); };

    if (!tell(Status::Starting)) return;
    while (!stopping_) {
        if (paused_) {
            if (source && effects_ready_) motion_->Forget();
            source.reset();
            failed = false;
            // Repeating it is how we notice that the viewer has gone.
            if (!tell(Status::Paused)) return;
            WaitForSingleObject(changed_, 500);
            continue;
        }
        const std::wstring wanted = Camera();
        if (wanted != open_id) { source.reset(); failed = false; }
        if (!source) {
            // Not when trying again, or the card would flicker once a second.
            if (!failed && !tell(Status::Starting)) return;
            open_id = wanted;
            source = pattern_ ? MakePattern() : MakeWebcam(wanted, share);
            const Status opened = source->Open();
            if (opened != Status::Live) {
                source.reset();
                share = opened == Status::CameraBusy && !share;
                failed = true;
                if (!tell(opened)) return;
                WaitForSingleObject(changed_, 1000);
                continue;
            }
            failed = false;
            if (effects_ready_) motion_->Forget();  // what was seen before may be another webcam, or another time
        }
        const Status got = source->Next(frame, changed_);
        if (got == Status::Live) {
            if (paused_) continue;  // paused while this one was on its way
            if (effects_ready_) {
                try {
                    motion_->Process(frame, std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count());
                } catch (const std::exception& e) {
                    // Never fall back to the plain picture: it may be one that was meant to be hidden or blurred.
                    Log(L"An effect failed: %hs", e.what());
                    if (!tell(Status::CameraError)) return;
                    continue;
                }
            } else if (black_) {
                const auto chroma = frame.nv12.begin() + ptrdiff_t(size_t{frame.width} * frame.height);
                std::fill(frame.nv12.begin(), chroma, uint8_t(16));
                std::fill(chroma, frame.nv12.end(), uint8_t(128));
            } else if (Chosen().blur) {
                // Asked to blur the room and unable to, so do not show it.
                if (!tell(Status::NoBlur)) return;
                WaitForSingleObject(changed_, 500);
                continue;
            }
            ++frame.sequence;
            status_ = Status::Live;
            if (!pipe.Send(frame)) return;
        } else if (got != Status::Starting) {
            source.reset();
            share = got == Status::CameraBusy && !share;
            if (share) continue;  // at once: this is not a fault
            failed = true;
            if (!tell(got)) return;
            WaitForSingleObject(changed_, 1000);
        }
    }
}

}  // namespace molecam
