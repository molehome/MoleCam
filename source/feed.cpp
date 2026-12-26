#include "feed.h"

#include <chrono>
#include <string>

namespace molecam {
namespace {
constexpr DWORD kRetry = 250;       // between attempts to find the app
constexpr ULONGLONG kStale = 1500;  // a picture older than this is no longer "live"

// The program that may send pictures. Only an administrator can put a file beside this DLL. The tests build it with their own name.
#ifndef MOLECAM_SENDER
#define MOLECAM_SENDER L"MoleCam.exe"
#endif

// Any program can make a pipe with our name before the app does, so see who is at the other end. If in doubt, no.
bool FromOurApp(HANDLE pipe) {
    static const int here = 0;
    HMODULE self = nullptr;
    wchar_t text[1024];
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&here), &self)) return false;
    DWORD length = GetModuleFileNameW(self, text, DWORD(std::size(text)));
    if (!length || length >= std::size(text)) return false;
    std::wstring wanted(text, length);
    const size_t slash = wanted.find_last_of(L'\\');
    if (slash == std::wstring::npos) return false;
    wanted.replace(slash + 1, std::wstring::npos, MOLECAM_SENDER);

    ULONG id = 0;
    if (!GetNamedPipeServerProcessId(pipe, &id)) return false;
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
    if (!process) return false;
    length = DWORD(std::size(text));
    const BOOL named = QueryFullProcessImageNameW(process, 0, text, &length);
    CloseHandle(process);
    return named && CompareStringOrdinal(wanted.c_str(), int(wanted.size()), text, int(length), TRUE) == CSTR_EQUAL;
}

}  // namespace

bool Feed::Start() {
    if (thread_.joinable()) return true;
    stop_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    io_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!stop_ || !io_) { Stop(); return false; }
    try {
        thread_ = std::thread([this] { Run(); });
    } catch (...) {
        Stop();
        return false;
    }
    return true;
}

void Feed::Stop() {
    if (stop_) SetEvent(stop_);
    if (thread_.joinable()) thread_.join();
    if (io_) CloseHandle(io_);
    if (stop_) CloseHandle(stop_);
    io_ = stop_ = nullptr;
}

void Feed::Wake() {
    { std::lock_guard hold(lock_); woken_ = true; }
    changed_.notify_all();
}

std::shared_ptr<const Frame> Feed::Wait(uint64_t& seen, DWORD milliseconds, Status& status) {
    std::unique_lock hold(lock_);
    changed_.wait_for(hold, std::chrono::milliseconds(milliseconds), [&] { return woken_ || version_ != seen; });
    woken_ = false;
    seen = version_;
    status = status_;
    if (status_ != Status::Live || !newest_) return nullptr;
    if (GetTickCount64() - arrived_ > kStale) { status = Status::CameraError; return nullptr; }
    return newest_;
}

void Feed::Publish(std::shared_ptr<Frame> frame, Status status) {
    {
        std::lock_guard hold(lock_);
        if (frame) { spare_ = std::move(newest_); newest_ = std::move(frame); arrived_ = GetTickCount64(); }
        status_ = status;
        ++version_;
    }
    changed_.notify_all();
}

void Feed::Run() {
    while (WaitForSingleObject(stop_, 0) == WAIT_TIMEOUT) {
        // Read only, and "identification" so that whatever owns the pipe cannot act as this service.
        HANDLE pipe = CreateFileW(kPipeName, GENERIC_READ, 0, nullptr, OPEN_EXISTING,
                                  FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
        if (pipe != INVALID_HANDLE_VALUE) {
            try { if (FromOurApp(pipe)) Serve(pipe); } catch (...) {}
            CloseHandle(pipe);
            Publish(nullptr, Status::NoApp);
        }
        WaitForSingleObject(stop_, kRetry);
    }
}

void Feed::Serve(HANDLE pipe) {
    Header header;
    while (Read(pipe, &header, sizeof header) && Valid(header)) {
        if (header.kind == Kind::Status) { Publish(nullptr, header.status); continue; }
        std::shared_ptr<Frame> frame;
        {
            std::lock_guard hold(lock_);
            if (spare_ && spare_.use_count() == 1) frame = std::move(spare_);
        }
        if (!frame) frame = std::make_shared<Frame>();
        frame->width = header.width;
        frame->height = header.height;
        frame->sequence = header.sequence;
        frame->nv12.resize(header.payload);
        if (!Read(pipe, frame->nv12.data(), header.payload)) return;
        Publish(std::move(frame), Status::Live);
    }
}

bool Feed::Read(HANDLE pipe, void* to, DWORD bytes) {
    auto* at = static_cast<uint8_t*>(to);
    while (bytes) {
        OVERLAPPED o{};
        o.hEvent = io_;
        ResetEvent(io_);
        DWORD got = 0;
        if (!ReadFile(pipe, at, bytes, nullptr, &o) && GetLastError() != ERROR_IO_PENDING) return false;
        HANDLE either[] = {stop_, io_};
        if (WaitForMultipleObjects(2, either, FALSE, INFINITE) != WAIT_OBJECT_0 + 1) {
            CancelIoEx(pipe, &o);
            GetOverlappedResult(pipe, &o, &got, TRUE);  // the buffer must not be written to after we return
            return false;
        }
        if (!GetOverlappedResult(pipe, &o, &got, FALSE) || !got) return false;
        at += got;
        bytes -= got;
    }
    return true;
}

}  // namespace molecam
