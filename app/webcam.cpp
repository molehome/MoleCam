#include "webcam.h"

#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mmsystem.h>
#include <wrl/client.h>
#include <wrl/implements.h>

#include <algorithm>
#include <mutex>

#include "ids.h"
#include "log.h"

using Microsoft::WRL::ComPtr;

namespace molecam {
namespace {

constexpr DWORD kVideo = DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM);

struct Devices {
    IMFActivate** list = nullptr;
    UINT32 count = 0;
    Devices() {
        ComPtr<IMFAttributes> want;
        if (SUCCEEDED(MFCreateAttributes(&want, 1)) &&
            SUCCEEDED(want->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID)))
            MFEnumDeviceSources(want.Get(), &list, &count);
    }
    ~Devices() {
        for (UINT32 i = 0; i < count; ++i) list[i]->Release();
        CoTaskMemFree(list);
    }
    Devices(const Devices&) = delete;
};

std::wstring Text(IMFActivate* device, REFGUID key) {
    PWSTR value = nullptr;
    UINT32 length = 0;
    std::wstring text;
    if (SUCCEEDED(device->GetAllocatedString(key, &value, &length))) text.assign(value, length);
    CoTaskMemFree(value);
    return text;
}

CameraInfo Describe(IMFActivate* device) {
    CameraInfo c{Text(device, MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME),
                 Text(device, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK)};
    std::wstring id = c.id;
    std::transform(id.begin(), id.end(), id.begin(), [](wchar_t ch) { return wchar_t(towlower(ch)); });
    c.is_virtual = id.find(L"vcamdevapi") != std::wstring::npos || c.name.find(L"Virtual") != std::wstring::npos;
    return c;
}

bool Ours(const CameraInfo& c) { return c.name.starts_with(MOLECAM_CAMERA_NAME); }

Status Explain(HRESULT hr) {
    switch (hr) {
        case E_ACCESSDENIED: return Status::CameraBlocked;
        case MF_E_HW_MFT_FAILED_START_STREAMING:
        case MF_E_VIDEO_RECORDING_DEVICE_PREEMPTED:
        case HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION):
        case HRESULT_FROM_WIN32(ERROR_BUSY): return Status::CameraBusy;
        case MF_E_VIDEO_RECORDING_DEVICE_INVALIDATED:
        case HRESULT_FROM_WIN32(ERROR_DEVICE_NOT_CONNECTED): return Status::NoCamera;
        default: return Status::CameraError;
    }
}

// Pictures come back on another thread, so a webcam that hangs cannot hang us.
class Inbox : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IMFSourceReaderCallback> {
public:
    HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    ~Inbox() { CloseHandle(ready); }

    IFACEMETHODIMP OnReadSample(HRESULT status, DWORD, DWORD flags, LONGLONG, IMFSample* sample) override {
        {
            std::lock_guard hold(lock_);
            status_ = status;
            flags_ = flags;
            sample_ = sample;
        }
        SetEvent(ready);
        return S_OK;
    }
    IFACEMETHODIMP OnFlush(DWORD) override { return S_OK; }
    IFACEMETHODIMP OnEvent(DWORD, IMFMediaEvent*) override { return S_OK; }

    HRESULT Take(ComPtr<IMFSample>& sample, DWORD& flags) {
        std::lock_guard hold(lock_);
        sample = std::move(sample_);
        flags = flags_;
        return status_;
    }

private:
    std::mutex lock_;
    HRESULT status_ = S_OK;
    DWORD flags_ = 0;
    ComPtr<IMFSample> sample_;
};

class Webcam : public PictureSource {
public:
    Webcam(std::wstring id, bool share) : id_(std::move(id)), share_(share) {}
    ~Webcam() override {
        reader_.Reset();
        if (source_) source_->Shutdown();
    }

    Status Open() override {
        const HRESULT hr = TryOpen();
        if (SUCCEEDED(hr)) return Status::Live;
        const Status why = hr == MF_E_NOT_FOUND ? Status::NoCamera : Explain(hr);
        Log(L"Could not open the webcam: 0x%08lX", hr);
        return why;
    }

    Status Next(Frame& frame, HANDLE interrupt) override {
        for (;;) {
            if (!asked_) {
                if (const HRESULT hr = Ask(); FAILED(hr)) return Failed(hr);
            }
            HANDLE either[] = {interrupt, inbox_->ready};
            const DWORD got = WaitForMultipleObjects(2, either, FALSE, 4000);
            if (got == WAIT_OBJECT_0) return Status::Starting;
            if (got != WAIT_OBJECT_0 + 1) {
                Log(L"The webcam has sent nothing for 4 seconds");
                return Status::CameraError;
            }
            asked_ = false;
            ComPtr<IMFSample> sample;
            DWORD flags = 0;
            const HRESULT hr = inbox_->Take(sample, flags);
            if (FAILED(hr)) return Failed(hr);
            if (flags & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_ENDOFSTREAM)) return Failed(MF_E_VIDEO_RECORDING_DEVICE_INVALIDATED);
            if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
                const HRESULT size = ReadSize();
                if (FAILED(size)) return Failed(size);
            }
            // Ask for the next one before dealing with this one, so that the webcam is never kept waiting.
            if (const HRESULT next = Ask(); FAILED(next)) return Failed(next);
            if (!sample) continue;  // a gap, not a picture
            if (Copy(sample.Get(), frame)) return Status::Live;
            Log(L"The webcam sent a picture of an unexpected size");
            return Status::CameraError;
        }
    }

private:
    HRESULT Ask() {
        const HRESULT hr = reader_->ReadSample(kVideo, 0, nullptr, nullptr, nullptr, nullptr);
        asked_ = SUCCEEDED(hr);
        return hr;
    }

    static Status Failed(HRESULT hr) {
        Log(L"The webcam stopped: 0x%08lX", hr);
        return Explain(hr);
    }

    HRESULT Pick(ComPtr<IMFActivate>& chosen, CameraInfo& info) {
        Devices devices;
        int best = -1;
        for (UINT32 i = 0; i < devices.count; ++i) {
            const CameraInfo c = Describe(devices.list[i]);
            if (Ours(c)) continue;
            const int score = c.id == id_ ? 2 : c.is_virtual ? 0 : 1;
            if (score > best) { best = score; chosen = devices.list[i]; info = c; }
        }
        return chosen ? S_OK : MF_E_NOT_FOUND;
    }

    HRESULT TryOpen() {
        const auto began = GetTickCount64();
        ComPtr<IMFActivate> device;
        CameraInfo info;
        HRESULT hr = Pick(device, info);
        const auto picked = GetTickCount64();
        if (FAILED(hr)) return hr;
        if (share_) device->SetUINT32(MF_DEVSOURCE_ATTRIBUTE_FRAMESERVER_SHARE_MODE, 1);
        if (FAILED(hr = device->ActivateObject(IID_PPV_ARGS(&source_)))) return hr;
        const auto activated = GetTickCount64();
        inbox_ = Microsoft::WRL::Make<Inbox>();
        ComPtr<IMFAttributes> how;
        if (FAILED(hr = MFCreateAttributes(&how, 4))) return hr;
        how->SetUnknown(MF_SOURCE_READER_ASYNC_CALLBACK, inbox_.Get());
        how->SetUINT32(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, TRUE);
        how->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE);
        how->SetUINT32(MF_LOW_LATENCY, TRUE);
        if (FAILED(hr = MFCreateSourceReaderFromMediaSource(source_.Get(), how.Get(), &reader_))) return hr;
        reader_->SetStreamSelection(DWORD(MF_SOURCE_READER_ALL_STREAMS), FALSE);
        if (FAILED(hr = reader_->SetStreamSelection(kVideo, TRUE))) return hr;
        if (FAILED(hr = ChooseMode())) return hr;
        const auto now = GetTickCount64();
        Log(L"Using \"%ls\" at %ux%u%ls (ready in %llu ms: find %llu, open %llu, set up %llu)", info.name.c_str(), width_, height_,
            share_ ? L", shared with another app" : L"", now - began, picked - began, activated - picked, now - activated);
        return S_OK;
    }

    HRESULT ChooseMode() {
        std::vector<std::pair<int, ComPtr<IMFMediaType>>> modes;
        for (DWORD i = 0;; ++i) {
            ComPtr<IMFMediaType> type;
            if (FAILED(reader_->GetNativeMediaType(kVideo, i, &type))) break;
            GUID format{};
            UINT32 w = 0, h = 0, n = 0, d = 0;
            type->GetGUID(MF_MT_SUBTYPE, &format);
            MFGetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, &w, &h);
            MFGetAttributeRatio(type.Get(), MF_MT_FRAME_RATE, &n, &d);
            const bool plain = format == MFVideoFormat_NV12 || format == MFVideoFormat_YUY2;
            int score = ScoreMode(w, h, d ? double(n) / d : 0, plain);
            if (format == MFVideoFormat_H264 || format == MFVideoFormat_HEVC) score -= 5000;  // slow to start and to decode
            if (ValidSize(w, h)) modes.emplace_back(score, type);
        }
        std::stable_sort(modes.begin(), modes.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        // A driver can list a mode that it then refuses, so work down the list.
        HRESULT hr = MF_E_INVALIDMEDIATYPE;
        if (share_) {  // the other app chose the mode
            ComPtr<IMFMediaType> now;
            if (SUCCEEDED(reader_->GetCurrentMediaType(kVideo, &now)) && SUCCEEDED(UseMode(now.Get()))) return S_OK;
        }
        for (const auto& [score, type] : modes) {
            if (SUCCEEDED(hr = UseMode(type.Get()))) return S_OK;
            Log(L"The webcam refused one of its own modes: 0x%08lX", hr);
        }
        return hr;
    }

    HRESULT UseMode(IMFMediaType* native) {
        HRESULT hr = reader_->SetCurrentMediaType(kVideo, nullptr, native);
        if (FAILED(hr)) return hr;
        ComPtr<IMFMediaType> out;
        if (FAILED(hr = MFCreateMediaType(&out))) return hr;
        out->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        out->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
        // Without the size and speed, Windows is free to swap to another of the webcam's modes, often the smallest.
        UINT64 value = 0;
        for (const GUID& key : {MF_MT_FRAME_SIZE, MF_MT_FRAME_RATE})
            if (SUCCEEDED(native->GetUINT64(key, &value))) out->SetUINT64(key, value);
        if (FAILED(hr = reader_->SetCurrentMediaType(kVideo, nullptr, out.Get()))) return hr;
        return ReadSize();
    }

    HRESULT ReadSize() {
        ComPtr<IMFMediaType> type;
        const HRESULT hr = reader_->GetCurrentMediaType(kVideo, &type);
        if (FAILED(hr)) return hr;
        const HRESULT size = MFGetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, &width_, &height_);
        if (FAILED(size)) return size;
        return ValidSize(width_, height_) ? S_OK : MF_E_INVALIDMEDIATYPE;
    }

    bool Copy(IMFSample* sample, Frame& frame) {
        ComPtr<IMFMediaBuffer> buffer;
        if (FAILED(sample->ConvertToContiguousBuffer(&buffer))) return false;
        bool ok = false;
        ComPtr<IMF2DBuffer> plane;
        DWORD length = 0;
        if (SUCCEEDED(buffer.As(&plane)) && SUCCEEDED(plane->GetContiguousLength(&length))) {
            scratch_.resize(length);
            ok = SUCCEEDED(plane->ContiguousCopyTo(scratch_.data(), length)) &&
                 UnpackNv12(scratch_.data(), length, width_, height_, frame.nv12);
        } else {
            BYTE* data = nullptr;
            if (FAILED(buffer->Lock(&data, nullptr, &length))) return false;
            ok = UnpackNv12(data, length, width_, height_, frame.nv12);
            buffer->Unlock();
        }
        frame.width = width_;
        frame.height = height_;
        return ok;
    }

    std::wstring id_;
    bool share_;
    ComPtr<IMFMediaSource> source_;
    ComPtr<IMFSourceReader> reader_;
    ComPtr<Inbox> inbox_;
    std::vector<BYTE> scratch_;
    UINT32 width_ = 0, height_ = 0;
    bool asked_ = false;
};

class Pattern : public PictureSource {
public:
    Pattern() { timeBeginPeriod(1); }  // or a 33 ms wait takes 47
    ~Pattern() override { timeEndPeriod(1); }
    Status Open() override { return Status::Live; }
    Status Next(Frame& frame, HANDLE interrupt) override {
        if (WaitForSingleObject(interrupt, 33) == WAIT_OBJECT_0) return Status::Starting;
        DrawPattern(frame, 1920, 1080, ++tick_);
        return Status::Live;
    }

private:
    uint32_t tick_ = 0;
};

}  // namespace

std::vector<CameraInfo> ListCameras() {
    std::vector<CameraInfo> cameras;
    Devices devices;
    for (UINT32 i = 0; i < devices.count; ++i)
        if (CameraInfo c = Describe(devices.list[i]); !Ours(c)) cameras.push_back(std::move(c));
    return cameras;
}

std::unique_ptr<PictureSource> MakeWebcam(const std::wstring& id, bool share) { return std::make_unique<Webcam>(id, share); }
std::unique_ptr<PictureSource> MakePattern() { return std::make_unique<Pattern>(); }

}  // namespace molecam
