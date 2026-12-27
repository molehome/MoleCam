// Loads the camera DLL as Windows does and checks what comes out, with the app absent, running, paused and killed.
#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mmsystem.h>
#include <propvarutil.h>
#include <wrl/client.h>

#include <atomic>
#include <cstdio>
#include <functional>
#include <thread>

#include "ids.h"
#include "image.h"
#include "pipe_server.h"

using Microsoft::WRL::ComPtr;
using namespace molecam;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); ++failures; } } while (0)
#define OK(x) do { const HRESULT h_ = (x); if (FAILED(h_)) { std::printf("FAILED line %d: %s = 0x%08lX\n", __LINE__, #x, h_); std::fflush(stdout); _exit(1); } } while (0)

struct Token : IUnknown {  // stands in for the one that Windows attaches to a request
    static inline std::atomic<int> alive{0};
    std::atomic<ULONG> refs{1};
    Token() { ++alive; }
    virtual ~Token() { --alive; }
    STDMETHODIMP QueryInterface(REFIID iid, void** o) override {
        if (iid != __uuidof(IUnknown)) { *o = nullptr; return E_NOINTERFACE; }
        *o = this; AddRef(); return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++refs; }
    STDMETHODIMP_(ULONG) Release() override { const ULONG left = --refs; if (!left) delete this; return left; }
};

struct Picture { std::vector<BYTE> bytes; LONGLONG time = 0; };

class Player {
public:
    ComPtr<IMFMediaSource> source;
    ComPtr<IMFMediaStream> stream;

    void Start(REFGUID format, UINT32 width, UINT32 height) {
        ComPtr<IMFPresentationDescriptor> d;
        ComPtr<IMFStreamDescriptor> s;
        ComPtr<IMFMediaTypeHandler> h;
        BOOL selected;
        OK(source->CreatePresentationDescriptor(&d));
        OK(d->GetStreamDescriptorByIndex(0, &selected, &s));
        OK(s->GetMediaTypeHandler(&h));
        DWORD count = 0;
        OK(h->GetMediaTypeCount(&count));
        bool found = false;
        for (DWORD i = 0; i < count && !found; ++i) {
            ComPtr<IMFMediaType> t; GUID g; UINT32 w, hh;
            OK(h->GetMediaTypeByIndex(i, &t));
            OK(t->GetGUID(MF_MT_SUBTYPE, &g));
            OK(MFGetAttributeSize(t.Get(), MF_MT_FRAME_SIZE, &w, &hh));
            if (g == format && w == width && hh == height) { OK(h->SetCurrentMediaType(t.Get())); found = true; }
        }
        CHECK(found);
        OK(d->SelectStream(0));
        PROPVARIANT at; PropVariantInit(&at);
        OK(source->Start(d.Get(), nullptr, &at));
        for (bool started = false; !started;) {
            ComPtr<IMFMediaEvent> e; MediaEventType type;
            OK(source->GetEvent(0, &e));
            OK(e->GetType(&type));
            if (type == MENewStream || type == MEUpdatedStream) {
                PROPVARIANT v; OK(e->GetValue(&v));
                OK(v.punkVal->QueryInterface(IID_PPV_ARGS(stream.ReleaseAndGetAddressOf())));
                PropVariantClear(&v);
            }
            started = type == MESourceStarted;
        }
    }

    Picture Next() {
        ComPtr<IUnknown> token;
        token.Attach(new Token);
        Picture p;
        {
            OK(stream->RequestSample(token.Get()));
            ComPtr<IMFSample> sample;
            while (!sample) {
                ComPtr<IMFMediaEvent> e; MediaEventType type;
                OK(stream->GetEvent(0, &e));
                OK(e->GetType(&type));
                if (type != MEMediaSample) continue;
                PROPVARIANT v; OK(e->GetValue(&v));
                OK(v.punkVal->QueryInterface(IID_PPV_ARGS(&sample)));
                PropVariantClear(&v);
            }
            ComPtr<IUnknown> back;
            OK(sample->GetUnknown(MFSampleExtension_Token, IID_PPV_ARGS(&back)));
            CHECK(back == token);
            OK(sample->GetSampleTime(&p.time));
            ComPtr<IMFMediaBuffer> b; ComPtr<IMF2DBuffer> plane; DWORD size;
            OK(sample->GetBufferByIndex(0, &b));
            OK(b.As(&plane));
            OK(plane->GetContiguousLength(&size));
            p.bytes.resize(size);
            OK(plane->ContiguousCopyTo(p.bytes.data(), size));
        }
        return p;
    }

    // Time allowed for a change to come through, then the first picture that matches.
    bool Until(const std::function<bool(const Picture&)>& match, int milliseconds = 4000) {
        const auto end = GetTickCount64() + milliseconds;
        while (GetTickCount64() < end) if (match(Next())) return true;
        return false;
    }
};

struct FakeApp {  // the app's real pipe, with a plain colour in place of the webcam
    HANDLE stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::atomic<bool> paused{false};
    std::thread thread;
    FakeApp() {
        thread = std::thread([this] {
            PipeServer pipe(stop);
            OK(pipe.Open(true));
            Frame f; f.width = 1920; f.height = 1080; f.nv12.assign(Nv12Size(1920, 1080), 150);
            while (pipe.WaitForViewer()) {
                while (WaitForSingleObject(stop, 33) == WAIT_TIMEOUT) if (!(paused ? pipe.Send(Status::Paused) : pipe.Send(f))) break;
                pipe.Disconnect();
            }
        });
    }
    ~FakeApp() { SetEvent(stop); thread.join(); CloseHandle(stop); }
};

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::set_terminate([] { std::printf("terminated by an exception\n"); _exit(3); });
    if (argc < 2) return 2;
    OK(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    OK(MFStartup(MF_VERSION));
    timeBeginPeriod(1);  // or a 33 ms wait takes 47
    HMODULE dll = LoadLibraryA(argv[1]);
    if (!dll) { std::printf("Could not load %s: %lu\n", argv[1], GetLastError()); return 1; }
    auto get = reinterpret_cast<HRESULT(STDAPICALLTYPE*)(REFCLSID, REFIID, void**)>(GetProcAddress(dll, "DllGetClassObject"));
    auto idle = reinterpret_cast<HRESULT(STDAPICALLTYPE*)()>(GetProcAddress(dll, "DllCanUnloadNow"));
    CLSID clsid; OK(CLSIDFromString(MOLECAM_CLSID_WIDE, &clsid));
    {
        ComPtr<IClassFactory> factory; ComPtr<IMFActivate> activate; ComPtr<IUnknown> none;
        OK(get(clsid, IID_PPV_ARGS(&factory)));
        CHECK(get(GUID_NULL, IID_PPV_ARGS(&none)) == CLASS_E_CLASSNOTAVAILABLE);
        OK(factory->CreateInstance(nullptr, IID_PPV_ARGS(&activate)));
        Player p;
        OK(activate->ActivateObject(IID_PPV_ARGS(&p.source)));
        ComPtr<IMFMediaSourceEx> ex; ComPtr<IMFMediaEventGenerator> events; ComPtr<IMFSampleAllocatorControl> control;
        OK(p.source.As(&ex)); OK(p.source.As(&events)); OK(p.source.As(&control));

        std::printf("The app's pipe: closed to ordinary programs\n");
        if (argc == 2) {
            const HANDLE stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            {
                PipeServer pipe(stop);
                OK(pipe.Open());
                std::thread wait([&] { pipe.WaitForViewer(); });
                for (DWORD want : {DWORD(GENERIC_READ), DWORD(FILE_READ_ATTRIBUTES), DWORD(READ_CONTROL), DWORD(WRITE_DAC), DWORD(WRITE_OWNER)}) {
                    const HANDLE h = CreateFileW(kPipeName, want, 0, nullptr, OPEN_EXISTING, 0, nullptr);
                    const DWORD e = GetLastError();
                    CHECK(h == INVALID_HANDLE_VALUE && e == ERROR_ACCESS_DENIED);
                    if (h != INVALID_HANDLE_VALUE) { std::printf("  let in for %lx\n", want); CloseHandle(h); }
                }
                SetEvent(stop);
                wait.join();
            }
            CloseHandle(stop);
        }

        const auto live = [](const Picture& x) { return x.bytes[0] == 150; };
        const auto dark = [](const Picture& x) { return x.bytes[0] < 60; };

        if (argc > 2) {  // the DLL as it ships, which must not take pictures from this program
            std::printf("A stranger with the app's pipe: only ever a card\n");
            FakeApp stranger;
            p.Start(MFVideoFormat_NV12, 1920, 1080);
            CHECK(!p.Until([&](const Picture& x) { return !dark(x); }, 4000));
            OK(p.source->Shutdown());
            std::printf(failures ? "%d checks failed\n" : "Refused, as it should be\n", failures);
            _exit(failures != 0);
        }

        std::printf("No app: a card\n");
        p.Start(MFVideoFormat_NV12, 1920, 1080);
        Picture a = p.Next(), b = p.Next();
        CHECK(a.bytes.size() == Nv12Size(1920, 1080) && dark(a) && b.time > a.time);
        {
            FakeApp app;
            std::printf("App running: live\n");
            CHECK(p.Until(live));
            const Picture x = p.Next();
            CHECK(x.bytes.back() == 150);
            const auto start = GetTickCount64();
            for (int i = 0; i < 60; ++i) p.Next();
            const double fps = 60000.0 / double(GetTickCount64() - start);
            std::printf("  %.1f pictures a second\n", fps);
#ifndef MOLECAM_CHECK_MEMORY  // which makes everything slower
            CHECK(fps > 25 && fps < 35);
#endif
            std::printf("Paused: a card, then live again\n");
            app.paused = true;  CHECK(p.Until(dark));
            app.paused = false; CHECK(p.Until(live));

            std::printf("Every size and format\n");
            for (const GUID& g : {MFVideoFormat_NV12, MFVideoFormat_YUY2})
                for (auto [w, h] : {std::pair{1920u, 1080u}, {1280u, 720u}, {640u, 480u}, {640u, 360u}}) {
                    OK(p.source->Stop());
                    p.Start(g, w, h);
                    const size_t size = g == MFVideoFormat_NV12 ? Nv12Size(w, h) : size_t{w} * h * 2;
                    const size_t middle = (size_t{h} / 2 * w + w / 2) * (g == MFVideoFormat_NV12 ? 1 : 2);
                    CHECK(p.Until([&](const Picture& y) { return y.bytes.size() == size && y.bytes[middle] == 150; }));
                }
            OK(p.source->Stop());
            p.Start(MFVideoFormat_NV12, 1920, 1080);
            CHECK(p.Until(live));
        }
        std::printf("App gone: a card, not the last picture\n");
        CHECK(p.Until(dark));
        {
            FakeApp again;
            std::printf("App back: live\n");
            CHECK(p.Until(live));
            OK(p.source->Shutdown());  // while pictures are flowing
        }
        CHECK(p.source->Shutdown() == MF_E_SHUTDOWN);
        CHECK(p.stream->RequestSample(nullptr) == MF_E_SHUTDOWN);
        OK(activate->DetachObject());
    }
    CHECK(idle() == S_OK);  // nothing leaked
    CHECK(Token::alive == 0);
    MFShutdown();
    std::printf(failures ? "%d checks failed\n" : "All camera tests passed\n", failures);
    return failures != 0;
}
