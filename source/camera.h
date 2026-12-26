// The camera that Windows sees: one source with one colour video stream.
//
// Microsoft's Windows-Camera samples and Simon Mourier's VCamSample (both MIT) showed what the Windows camera service
// expects of these objects.
#pragma once
#include <windows.h>
#include <unknwn.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mferror.h>
#include <ks.h>
#include <ksproxy.h>
#include <ksmedia.h>
#include <wrl/client.h>
#include <wrl/implements.h>
#include <wrl/module.h>

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

#include <feed.h>
#include <ids.h>
#include <modes.h>

namespace molecam {

using Microsoft::WRL::ChainInterfaces;
using Microsoft::WRL::ClassicCom;
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::RuntimeClass;
using Microsoft::WRL::RuntimeClassFlags;

#define MOLECAM_TRY(x) do { const HRESULT hr_ = (x); if (FAILED(hr_)) return hr_; } while (0)

class Stream : public RuntimeClass<RuntimeClassFlags<ClassicCom>,
                                   ChainInterfaces<IMFMediaStream2, IMFMediaStream, IMFMediaEventGenerator>, IKsControl> {
public:
    ~Stream() { Halt(); }
    HRESULT RuntimeClassInitialize(IMFMediaSource* source);

    IFACEMETHODIMP BeginGetEvent(IMFAsyncCallback* callback, IUnknown* state) override;
    IFACEMETHODIMP EndGetEvent(IMFAsyncResult* result, IMFMediaEvent** event) override;
    IFACEMETHODIMP GetEvent(DWORD flags, IMFMediaEvent** event) override;
    IFACEMETHODIMP QueueEvent(MediaEventType type, REFGUID extended, HRESULT status, const PROPVARIANT* value) override;
    IFACEMETHODIMP GetMediaSource(IMFMediaSource** source) override;
    IFACEMETHODIMP GetStreamDescriptor(IMFStreamDescriptor** descriptor) override;
    IFACEMETHODIMP RequestSample(IUnknown* token) override;
    IFACEMETHODIMP SetStreamState(MF_STREAM_STATE state) override;
    IFACEMETHODIMP GetStreamState(MF_STREAM_STATE* state) override;
    IFACEMETHODIMP KsProperty(PKSPROPERTY, ULONG, LPVOID, ULONG, ULONG* returned) override;
    IFACEMETHODIMP KsMethod(PKSMETHOD, ULONG, LPVOID, ULONG, ULONG* returned) override;
    IFACEMETHODIMP KsEvent(PKSEVENT, ULONG, LPVOID, ULONG, ULONG* returned) override;

    HRESULT Start(IMFMediaType* type);
    HRESULT Stop();
    void Shutdown();
    HRESULT SetAllocator(IUnknown* allocator);
    HRESULT Attributes(IMFAttributes** attributes);

private:
    HRESULT Begin(IMFMediaType* type);
    void Halt();
    void Pump(ComPtr<IMFMediaEventQueue> queue, ComPtr<IMFVideoSampleAllocator> allocator);
    HRESULT Fill(IMFSample* sample, const Frame& frame);

    std::mutex lock_;
    ComPtr<IMFMediaSource> source_;
    ComPtr<IMFMediaEventQueue> queue_;
    ComPtr<IMFStreamDescriptor> descriptor_;
    ComPtr<IMFAttributes> attributes_;
    ComPtr<IMFVideoSampleAllocator> allocator_;
    ComPtr<IMFMediaType> type_;
    MF_STREAM_STATE state_ = MF_STREAM_STATE_STOPPED;

    // Set before the pump starts and unchanged while it runs.
    GUID format_{};
    UINT32 width_ = 0, height_ = 0;

    Feed feed_;
    std::thread pump_;
    std::atomic<bool> halting_{false};
    std::mutex waiting_lock_;
    std::condition_variable requested_;
    std::deque<ComPtr<IUnknown>> waiting_;  // one entry for each picture asked for and not yet sent
};

class Source : public RuntimeClass<RuntimeClassFlags<ClassicCom>,
                                   ChainInterfaces<IMFMediaSourceEx, IMFMediaSource, IMFMediaEventGenerator>,
                                   IMFGetService, IKsControl, IMFSampleAllocatorControl> {
public:
    HRESULT RuntimeClassInitialize(IMFAttributes* activation);

    IFACEMETHODIMP BeginGetEvent(IMFAsyncCallback* callback, IUnknown* state) override;
    IFACEMETHODIMP EndGetEvent(IMFAsyncResult* result, IMFMediaEvent** event) override;
    IFACEMETHODIMP GetEvent(DWORD flags, IMFMediaEvent** event) override;
    IFACEMETHODIMP QueueEvent(MediaEventType type, REFGUID extended, HRESULT status, const PROPVARIANT* value) override;
    IFACEMETHODIMP CreatePresentationDescriptor(IMFPresentationDescriptor** descriptor) override;
    IFACEMETHODIMP GetCharacteristics(DWORD* characteristics) override;
    IFACEMETHODIMP Pause() override { return MF_E_INVALID_STATE_TRANSITION; }
    IFACEMETHODIMP Shutdown() override;
    IFACEMETHODIMP Start(IMFPresentationDescriptor* descriptor, const GUID* timeFormat, const PROPVARIANT* position) override;
    IFACEMETHODIMP Stop() override;
    IFACEMETHODIMP GetSourceAttributes(IMFAttributes** attributes) override;
    IFACEMETHODIMP GetStreamAttributes(DWORD stream, IMFAttributes** attributes) override;
    // Pictures arrive in ordinary memory, so there is nothing to gain from the graphics card here.
    IFACEMETHODIMP SetD3DManager(IUnknown*) override { return E_NOTIMPL; }
    IFACEMETHODIMP GetService(REFGUID service, REFIID iid, LPVOID* object) override;
    IFACEMETHODIMP SetDefaultAllocator(DWORD stream, IUnknown* allocator) override;
    IFACEMETHODIMP GetAllocatorUsage(DWORD stream, DWORD* input, MFSampleAllocatorUsage* usage) override;
    IFACEMETHODIMP KsProperty(PKSPROPERTY, ULONG, LPVOID, ULONG, ULONG* returned) override;
    IFACEMETHODIMP KsMethod(PKSMETHOD, ULONG, LPVOID, ULONG, ULONG* returned) override;
    IFACEMETHODIMP KsEvent(PKSEVENT, ULONG, LPVOID, ULONG, ULONG* returned) override;

private:
    std::mutex lock_;
    ComPtr<IMFMediaEventQueue> queue_;  // null once shut down
    ComPtr<IMFPresentationDescriptor> descriptor_;
    ComPtr<IMFAttributes> attributes_;
    ComPtr<Stream> stream_;
    bool started_ = false;
};

}  // namespace molecam
