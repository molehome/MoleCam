// initguid.h makes the camera ids in ksmedia.h be defined here, not just declared. It has to come after ole2.h.
#include <windows.h>
#include <ole2.h>
#include <initguid.h>

#include "camera.h"

#include <propvarutil.h>

#include <algorithm>
#include <filesystem>
#include <mutex>
#include <vector>

namespace molecam {
namespace {

constexpr DWORD kStreamId = 0;
constexpr UINT32 kFps = 30;
constexpr LONGLONG kDuration = 10'000'000 / kFps;
constexpr size_t kMostWaiting = 30;

// What a camera driver answers for a control that it does not have.
const HRESULT kNoControl = HRESULT_FROM_WIN32(ERROR_SET_NOT_FOUND);

HRESULT NoControl(ULONG* returned) {
    if (returned) *returned = 0;
    return kNoControl;
}

HRESULT MakeType(REFGUID format, UINT32 width, UINT32 height, IMFMediaType** out) {
    const bool nv12 = format == MFVideoFormat_NV12;
    const UINT32 size = nv12 ? width * height * 3 / 2 : width * height * 2;
    ComPtr<IMFMediaType> type;
    MOLECAM_TRY(MFCreateMediaType(&type));
    MOLECAM_TRY(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video));
    MOLECAM_TRY(type->SetGUID(MF_MT_SUBTYPE, format));
    MOLECAM_TRY(type->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive));
    MOLECAM_TRY(type->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE));
    MOLECAM_TRY(type->SetUINT32(MF_MT_FIXED_SIZE_SAMPLES, TRUE));
    MOLECAM_TRY(type->SetUINT32(MF_MT_SAMPLE_SIZE, size));
    MOLECAM_TRY(type->SetUINT32(MF_MT_DEFAULT_STRIDE, nv12 ? width : width * 2));
    MOLECAM_TRY(type->SetUINT32(MF_MT_AVG_BITRATE, size * 8 * kFps));
    MOLECAM_TRY(MFSetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, width, height));
    MOLECAM_TRY(MFSetAttributeRatio(type.Get(), MF_MT_FRAME_RATE, kFps, 1));
    MOLECAM_TRY(MFSetAttributeRatio(type.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1));
    return type.CopyTo(out);
}

HRESULT DescribeStream(IMFAttributes* to) {
    MOLECAM_TRY(to->SetGUID(MF_DEVICESTREAM_STREAM_CATEGORY, PINNAME_VIDEO_CAPTURE));
    MOLECAM_TRY(to->SetUINT32(MF_DEVICESTREAM_STREAM_ID, kStreamId));
    MOLECAM_TRY(to->SetUINT32(MF_DEVICESTREAM_FRAMESERVER_SHARED, 1));
    return to->SetUINT32(MF_DEVICESTREAM_ATTRIBUTE_FRAMESOURCE_TYPES, MFFrameSourceTypes_Color);
}

// GetEvent can block for ever, so it must not hold the lock.
HRESULT TakeQueue(std::mutex& lock, const ComPtr<IMFMediaEventQueue>& from, ComPtr<IMFMediaEventQueue>& to) {
    std::lock_guard hold(lock);
    to = from;
    return to ? S_OK : MF_E_SHUTDOWN;
}

}  // namespace

// ---------------------------------------------------------------- Stream

HRESULT Stream::RuntimeClassInitialize(IMFMediaSource* source) {
    std::vector<ComPtr<IMFMediaType>> types;
    std::vector<IMFMediaType*> list;
    for (const Mode& m : Modes()) {
        types.emplace_back();
        MOLECAM_TRY(MakeType(m.format, m.width, m.height, &types.back()));
        list.push_back(types.back().Get());
    }
    MOLECAM_TRY(MFCreateStreamDescriptor(kStreamId, DWORD(list.size()), list.data(), &descriptor_));
    ComPtr<IMFMediaTypeHandler> handler;
    MOLECAM_TRY(descriptor_->GetMediaTypeHandler(&handler));
    MOLECAM_TRY(handler->SetCurrentMediaType(list[0]));
    MOLECAM_TRY(DescribeStream(descriptor_.Get()));
    MOLECAM_TRY(MFCreateAttributes(&attributes_, 4));
    MOLECAM_TRY(DescribeStream(attributes_.Get()));
    MOLECAM_TRY(MFCreateEventQueue(&queue_));
    source_ = source;
    return S_OK;
}

IFACEMETHODIMP Stream::BeginGetEvent(IMFAsyncCallback* callback, IUnknown* state) {
    ComPtr<IMFMediaEventQueue> queue;
    MOLECAM_TRY(TakeQueue(lock_, queue_, queue));
    return queue->BeginGetEvent(callback, state);
}

IFACEMETHODIMP Stream::EndGetEvent(IMFAsyncResult* result, IMFMediaEvent** event) {
    ComPtr<IMFMediaEventQueue> queue;
    MOLECAM_TRY(TakeQueue(lock_, queue_, queue));
    return queue->EndGetEvent(result, event);
}

IFACEMETHODIMP Stream::GetEvent(DWORD flags, IMFMediaEvent** event) {
    ComPtr<IMFMediaEventQueue> queue;
    MOLECAM_TRY(TakeQueue(lock_, queue_, queue));
    return queue->GetEvent(flags, event);
}

IFACEMETHODIMP Stream::QueueEvent(MediaEventType type, REFGUID extended, HRESULT status, const PROPVARIANT* data) {
    ComPtr<IMFMediaEventQueue> queue;
    MOLECAM_TRY(TakeQueue(lock_, queue_, queue));
    return queue->QueueEventParamVar(type, extended, status, data);
}

IFACEMETHODIMP Stream::GetMediaSource(IMFMediaSource** source) {
    if (!source) return E_POINTER;
    *source = nullptr;
    std::lock_guard hold(lock_);
    return source_ ? source_.CopyTo(source) : MF_E_SHUTDOWN;
}

IFACEMETHODIMP Stream::GetStreamDescriptor(IMFStreamDescriptor** descriptor) {
    if (!descriptor) return E_POINTER;
    *descriptor = nullptr;
    std::lock_guard hold(lock_);
    return descriptor_ ? descriptor_.CopyTo(descriptor) : MF_E_SHUTDOWN;
}

HRESULT Stream::Attributes(IMFAttributes** attributes) {
    std::lock_guard hold(lock_);
    return attributes_ ? attributes_.CopyTo(attributes) : MF_E_SHUTDOWN;
}

IFACEMETHODIMP Stream::RequestSample(IUnknown* token) {
    std::lock_guard hold(lock_);
    if (!queue_) return MF_E_SHUTDOWN;
    if (state_ != MF_STREAM_STATE_RUNNING) return MF_E_INVALIDREQUEST;
    {
        std::lock_guard waiting(waiting_lock_);
        if (waiting_.size() >= kMostWaiting) return MF_E_NOTACCEPTING;
        waiting_.emplace_back(token);
    }
    requested_.notify_one();
    return S_OK;
}

IFACEMETHODIMP Stream::GetStreamState(MF_STREAM_STATE* state) {
    if (!state) return E_POINTER;
    std::lock_guard hold(lock_);
    if (!queue_) return MF_E_SHUTDOWN;
    *state = state_;
    return S_OK;
}

IFACEMETHODIMP Stream::SetStreamState(MF_STREAM_STATE state) {
    std::lock_guard hold(lock_);
    if (!queue_) return MF_E_SHUTDOWN;
    if (state == state_) return S_OK;
    switch (state) {
        case MF_STREAM_STATE_RUNNING:
            if (state_ == MF_STREAM_STATE_PAUSED) { state_ = state; return S_OK; }
            return type_ ? Begin(type_.Get()) : MF_E_INVALID_STATE_TRANSITION;
        case MF_STREAM_STATE_PAUSED:
            if (state_ != MF_STREAM_STATE_RUNNING) return MF_E_INVALID_STATE_TRANSITION;
            state_ = state;
            return S_OK;
        case MF_STREAM_STATE_STOPPED:
            Halt();
            return S_OK;
    }
    return MF_E_INVALID_STATE_TRANSITION;
}

IFACEMETHODIMP Stream::KsProperty(PKSPROPERTY, ULONG, LPVOID, ULONG, ULONG* returned) { return NoControl(returned); }
IFACEMETHODIMP Stream::KsMethod(PKSMETHOD, ULONG, LPVOID, ULONG, ULONG* returned) { return NoControl(returned); }
IFACEMETHODIMP Stream::KsEvent(PKSEVENT, ULONG, LPVOID, ULONG, ULONG* returned) { return NoControl(returned); }

HRESULT Stream::SetAllocator(IUnknown* allocator) {
    std::lock_guard hold(lock_);
    if (!queue_) return MF_E_SHUTDOWN;
    if (state_ == MF_STREAM_STATE_RUNNING) return MF_E_INVALIDREQUEST;
    return allocator->QueryInterface(IID_PPV_ARGS(allocator_.ReleaseAndGetAddressOf()));
}

HRESULT Stream::Start(IMFMediaType* type) {
    std::lock_guard hold(lock_);
    if (!queue_) return MF_E_SHUTDOWN;
    MOLECAM_TRY(Begin(type));
    return queue_->QueueEventParamVar(MEStreamStarted, GUID_NULL, S_OK, nullptr);
}

HRESULT Stream::Stop() {
    std::lock_guard hold(lock_);
    if (!queue_) return MF_E_SHUTDOWN;
    Halt();
    return queue_->QueueEventParamVar(MEStreamStopped, GUID_NULL, S_OK, nullptr);
}

void Stream::Shutdown() {
    std::lock_guard hold(lock_);
    Halt();
    if (queue_) queue_->Shutdown();
    queue_.Reset();
    source_.Reset();
    descriptor_.Reset();
    attributes_.Reset();
    allocator_.Reset();
    type_.Reset();
}

HRESULT Stream::Begin(IMFMediaType* type) {
    Halt();
    GUID format;
    UINT32 width = 0, height = 0;
    MOLECAM_TRY(type->GetGUID(MF_MT_SUBTYPE, &format));
    MOLECAM_TRY(MFGetAttributeSize(type, MF_MT_FRAME_SIZE, &width, &height));
    if ((format != MFVideoFormat_NV12 && format != MFVideoFormat_YUY2) || !ValidSize(width, height)) return MF_E_INVALIDMEDIATYPE;
    if (!allocator_) MOLECAM_TRY(MFCreateVideoSampleAllocatorEx(IID_PPV_ARGS(&allocator_)));
    MOLECAM_TRY(allocator_->InitializeSampleAllocator(10, type));
    type_ = type;
    format_ = format;
    width_ = width;
    height_ = height;
    if (!feed_.Start()) return E_OUTOFMEMORY;
    halting_ = false;
    try {
        pump_ = std::thread([this, queue = queue_, allocator = allocator_] { Pump(queue, allocator); });
    } catch (...) {
        feed_.Stop();
        return E_OUTOFMEMORY;
    }
    state_ = MF_STREAM_STATE_RUNNING;
    return S_OK;
}

// The pump never takes lock_, so it is safe to wait for it here while holding that.
void Stream::Halt() {
    { std::lock_guard waiting(waiting_lock_); halting_ = true; }
    requested_.notify_all();
    feed_.Wake();
    if (pump_.joinable()) {
        pump_.join();
        allocator_->UninitializeSampleAllocator();
    }
    feed_.Stop();
    std::lock_guard waiting(waiting_lock_);
    waiting_.clear();
    state_ = MF_STREAM_STATE_STOPPED;
}

// Sends each new picture as it arrives, and repeats the last one (or a card) when none does.
void Stream::Pump(ComPtr<IMFMediaEventQueue> queue, ComPtr<IMFVideoSampleAllocator> allocator) {
    MFStartup(MF_VERSION, MFSTARTUP_LITE);
    uint64_t seen = 0;
    Frame card;
    Status shown = Status::Live;
    const auto began = GetTickCount64();
    while (!halting_) {
        // The request comes first: a picture that lands just before one must still be sent, not skipped.
        ComPtr<IUnknown> token;
        {
            std::unique_lock waiting(waiting_lock_);
            requested_.wait(waiting, [this] { return halting_ || !waiting_.empty(); });
            if (halting_) break;
            token = waiting_.front();
        }
        Status status;
        std::shared_ptr<const Frame> live = feed_.Wait(seen, 50, status);
        if (halting_) break;
        ComPtr<IMFSample> sample;
        if (FAILED(allocator->AllocateSample(&sample))) { Sleep(2); continue; }  // all in use; the request keeps its place
        HRESULT hr;
        try {
            if (!live) {
                // Finding the app takes a moment. Do not say that it is not running until that has had its chance.
                if (status == Status::NoApp && GetTickCount64() - began < 1500) status = Status::Starting;
                if (status == Status::Live) status = Status::Starting;
                if (status != shown || card.nv12.empty()) { card = DrawCard(status, width_, height_); shown = status; }
            }
            hr = Fill(sample.Get(), live ? *live : card);
        } catch (...) {
            hr = E_OUTOFMEMORY;
        }
        if (FAILED(hr)) { Sleep(2); continue; }
        sample->SetSampleTime(MFGetSystemTime());
        sample->SetSampleDuration(kDuration);
        if (token) sample->SetUnknown(MFSampleExtension_Token, token.Get());
        {
            std::lock_guard waiting(waiting_lock_);
            waiting_.pop_front();
        }
        token.Reset();  // the sample carries it now, and its owner may be gone as soon as that is delivered
        queue->QueueEventParamUnk(MEMediaSample, GUID_NULL, S_OK, sample.Get());
    }
    MFShutdown();
}

HRESULT Stream::Fill(IMFSample* sample, const Frame& frame) {
    ComPtr<IMFMediaBuffer> buffer;
    ComPtr<IMF2DBuffer2> plane;
    MOLECAM_TRY(sample->GetBufferByIndex(0, &buffer));
    MOLECAM_TRY(buffer.As(&plane));
    BYTE *first = nullptr, *start = nullptr;
    LONG pitch = 0;
    DWORD length = 0;
    MOLECAM_TRY(plane->Lock2DSize(MF2DBuffer_LockFlags_Write, &first, &pitch, &start, &length));
    const bool nv12 = format_ == MFVideoFormat_NV12;
    const uint64_t rows = nv12 ? uint64_t{height_} * 3 / 2 : height_;
    HRESULT hr = S_OK;
    if (pitch < LONG(nv12 ? width_ : width_ * 2) || uint64_t(pitch) * rows > length) {
        hr = MF_E_BUFFERTOOSMALL;
    } else {
        const Target target{first, pitch, width_, height_};
        nv12 ? WriteNv12(frame, target) : WriteYuy2(frame, target);
    }
    plane->Unlock2D();
    if (SUCCEEDED(hr)) {
        DWORD size = 0;
        if (SUCCEEDED(plane->GetContiguousLength(&size))) buffer->SetCurrentLength(size);
    }
    return hr;
}

// ---------------------------------------------------------------- Source

HRESULT Source::RuntimeClassInitialize(IMFAttributes* activation) {
    static std::once_flag once;
    std::call_once(once, [] {
        HMODULE self = nullptr;
        wchar_t path[MAX_PATH] = {};
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&once), &self);
        GetModuleFileNameW(self, path, MAX_PATH);
        try { UseCardPicture(std::filesystem::path(path).parent_path() / L"pictures"); } catch (...) {}  // then cards are plain
    });
    MOLECAM_TRY(MFCreateAttributes(&attributes_, 4));
    if (activation) MOLECAM_TRY(activation->CopyAllItems(attributes_.Get()));

    // Apps that know nothing of camera profiles rely on the "legacy" one being there.
    ComPtr<IMFSensorProfileCollection> profiles;
    ComPtr<IMFSensorProfile> profile;
    MOLECAM_TRY(MFCreateSensorProfileCollection(&profiles));
    MOLECAM_TRY(MFCreateSensorProfile(KSCAMERAPROFILE_Legacy, 0, nullptr, &profile));
    MOLECAM_TRY(profile->AddProfileFilter(kStreamId, L"((RES==;FRT<=30,1;SUT==))"));
    MOLECAM_TRY(profiles->AddProfile(profile.Get()));
    MOLECAM_TRY(attributes_->SetUnknown(MF_DEVICEMFT_SENSORPROFILE_COLLECTION, profiles.Get()));

    MOLECAM_TRY(Microsoft::WRL::MakeAndInitialize<Stream>(&stream_, static_cast<IMFMediaSourceEx*>(this)));
    ComPtr<IMFStreamDescriptor> stream;
    MOLECAM_TRY(stream_->GetStreamDescriptor(&stream));
    MOLECAM_TRY(MFCreatePresentationDescriptor(1, stream.GetAddressOf(), &descriptor_));
    return MFCreateEventQueue(&queue_);
}

IFACEMETHODIMP Source::BeginGetEvent(IMFAsyncCallback* callback, IUnknown* state) {
    ComPtr<IMFMediaEventQueue> queue;
    MOLECAM_TRY(TakeQueue(lock_, queue_, queue));
    return queue->BeginGetEvent(callback, state);
}

IFACEMETHODIMP Source::EndGetEvent(IMFAsyncResult* result, IMFMediaEvent** event) {
    ComPtr<IMFMediaEventQueue> queue;
    MOLECAM_TRY(TakeQueue(lock_, queue_, queue));
    return queue->EndGetEvent(result, event);
}

IFACEMETHODIMP Source::GetEvent(DWORD flags, IMFMediaEvent** event) {
    ComPtr<IMFMediaEventQueue> queue;
    MOLECAM_TRY(TakeQueue(lock_, queue_, queue));
    return queue->GetEvent(flags, event);
}

IFACEMETHODIMP Source::QueueEvent(MediaEventType type, REFGUID extended, HRESULT status, const PROPVARIANT* data) {
    ComPtr<IMFMediaEventQueue> queue;
    MOLECAM_TRY(TakeQueue(lock_, queue_, queue));
    return queue->QueueEventParamVar(type, extended, status, data);
}

IFACEMETHODIMP Source::CreatePresentationDescriptor(IMFPresentationDescriptor** descriptor) {
    if (!descriptor) return E_POINTER;
    *descriptor = nullptr;
    std::lock_guard hold(lock_);
    return queue_ ? descriptor_->Clone(descriptor) : MF_E_SHUTDOWN;
}

IFACEMETHODIMP Source::GetCharacteristics(DWORD* characteristics) {
    if (!characteristics) return E_POINTER;
    *characteristics = 0;
    std::lock_guard hold(lock_);
    if (!queue_) return MF_E_SHUTDOWN;
    *characteristics = MFMEDIASOURCE_IS_LIVE;
    return S_OK;
}

IFACEMETHODIMP Source::Shutdown() {
    std::lock_guard hold(lock_);
    if (!queue_) return MF_E_SHUTDOWN;
    stream_->Shutdown();
    queue_->Shutdown();
    queue_.Reset();
    stream_.Reset();
    descriptor_.Reset();
    attributes_.Reset();
    return S_OK;
}

IFACEMETHODIMP Source::Start(IMFPresentationDescriptor* wanted, const GUID* timeFormat, const PROPVARIANT* position) {
    if (!wanted || !position) return E_INVALIDARG;
    if (timeFormat && *timeFormat != GUID_NULL) return MF_E_UNSUPPORTED_TIME_FORMAT;
    std::lock_guard hold(lock_);
    if (!queue_) return MF_E_SHUTDOWN;

    DWORD count = 0;
    BOOL selected = FALSE, was = FALSE;
    ComPtr<IMFStreamDescriptor> stream, ours;
    MOLECAM_TRY(wanted->GetStreamDescriptorCount(&count));
    if (count != 1) return E_INVALIDARG;
    MOLECAM_TRY(wanted->GetStreamDescriptorByIndex(0, &selected, &stream));
    MOLECAM_TRY(descriptor_->GetStreamDescriptorByIndex(0, &was, &ours));
    // A new descriptor starts out selected, before any stream has been announced.
    was = was && started_;
    if (selected) {
        ComPtr<IMFMediaTypeHandler> handler;
        ComPtr<IMFMediaType> type;
        MOLECAM_TRY(stream->GetMediaTypeHandler(&handler));
        MOLECAM_TRY(handler->GetCurrentMediaType(&type));
        MOLECAM_TRY(descriptor_->SelectStream(0));
        MOLECAM_TRY(queue_->QueueEventParamUnk(was ? MEUpdatedStream : MENewStream, GUID_NULL, S_OK,
                                           static_cast<IMFMediaStream2*>(stream_.Get())));
        MOLECAM_TRY(stream_->Start(type.Get()));
    } else if (was) {
        MOLECAM_TRY(descriptor_->DeselectStream(0));
        MOLECAM_TRY(stream_->Stop());
    }
    started_ = true;
    PROPVARIANT now;
    InitPropVariantFromInt64(MFGetSystemTime(), &now);
    return queue_->QueueEventParamVar(MESourceStarted, GUID_NULL, S_OK, &now);
}

IFACEMETHODIMP Source::Stop() {
    std::lock_guard hold(lock_);
    if (!queue_) return MF_E_SHUTDOWN;
    if (!started_) return MF_E_INVALID_STATE_TRANSITION;
    started_ = false;
    MOLECAM_TRY(stream_->Stop());
    MOLECAM_TRY(descriptor_->DeselectStream(0));
    PROPVARIANT now;
    InitPropVariantFromInt64(MFGetSystemTime(), &now);
    return queue_->QueueEventParamVar(MESourceStopped, GUID_NULL, S_OK, &now);
}

IFACEMETHODIMP Source::GetSourceAttributes(IMFAttributes** attributes) {
    if (!attributes) return E_POINTER;
    *attributes = nullptr;
    std::lock_guard hold(lock_);
    return queue_ ? attributes_.CopyTo(attributes) : MF_E_SHUTDOWN;  // the real store, not a copy, as Windows requires
}

IFACEMETHODIMP Source::GetStreamAttributes(DWORD stream, IMFAttributes** attributes) {
    if (!attributes) return E_POINTER;
    *attributes = nullptr;
    std::lock_guard hold(lock_);
    if (!queue_) return MF_E_SHUTDOWN;
    return stream == kStreamId ? stream_->Attributes(attributes) : MF_E_NOT_FOUND;
}

IFACEMETHODIMP Source::GetService(REFGUID, REFIID, LPVOID* object) {
    if (!object) return E_POINTER;
    *object = nullptr;
    return MF_E_UNSUPPORTED_SERVICE;
}

IFACEMETHODIMP Source::SetDefaultAllocator(DWORD stream, IUnknown* allocator) {
    if (!allocator) return E_POINTER;
    std::lock_guard hold(lock_);
    if (!queue_) return MF_E_SHUTDOWN;
    return stream == kStreamId ? stream_->SetAllocator(allocator) : MF_E_NOT_FOUND;
}

IFACEMETHODIMP Source::GetAllocatorUsage(DWORD stream, DWORD* input, MFSampleAllocatorUsage* usage) {
    if (!input || !usage) return E_POINTER;
    std::lock_guard hold(lock_);
    if (!queue_) return MF_E_SHUTDOWN;
    if (stream != kStreamId) return MF_E_NOT_FOUND;
    *input = stream;
    *usage = MFSampleAllocatorUsage_UsesProvidedAllocator;
    return S_OK;
}

IFACEMETHODIMP Source::KsProperty(PKSPROPERTY, ULONG, LPVOID, ULONG, ULONG* returned) { return NoControl(returned); }
IFACEMETHODIMP Source::KsMethod(PKSMETHOD, ULONG, LPVOID, ULONG, ULONG* returned) { return NoControl(returned); }
IFACEMETHODIMP Source::KsEvent(PKSEVENT, ULONG, LPVOID, ULONG, ULONG* returned) { return NoControl(returned); }

}  // namespace molecam
