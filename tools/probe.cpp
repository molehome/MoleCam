// Opens the installed camera through Windows, as a video-call app does, and reports what it shows.
//   wcm-probe [card|pattern|live] [seconds] [file.nv12]
#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

#include <cstdio>
#include <string>
#include <vector>

#include "ids.h"

using Microsoft::WRL::ComPtr;
#define OK(x) do { const HRESULT h_ = (x); if (FAILED(h_)) { std::printf("%s = 0x%08lX\n", #x, h_); return 1; } } while (0)

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    const std::string want = argc > 1 ? argv[1] : "";
    const int seconds = argc > 2 ? atoi(argv[2]) : 5;
    OK(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    OK(MFStartup(MF_VERSION));
    ComPtr<IMFAttributes> a;
    OK(MFCreateAttributes(&a, 1));
    OK(a->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID));
    IMFActivate** list = nullptr; UINT32 count = 0;
    OK(MFEnumDeviceSources(a.Get(), &list, &count));
    ComPtr<IMFActivate> ours;
    for (UINT32 i = 0; i < count; ++i) {
        PWSTR name = nullptr, id = nullptr; UINT32 n;
        list[i]->GetAllocatedString(MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME, &name, &n);
        list[i]->GetAllocatedString(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK, &id, &n);
        std::printf("Camera: %ls\n        %ls\n", name ? name : L"?", id ? id : L"?");
        if (name && std::wstring(name).starts_with(WCM_CAMERA_NAME)) ours = list[i];
    }
    if (!ours) { std::printf("WinCam Motion is not in the list\n"); return 1; }
    ComPtr<IMFMediaSource> source; ComPtr<IMFSourceReader> reader; ComPtr<IMFMediaType> type;
    OK(ours->ActivateObject(IID_PPV_ARGS(&source)));
    OK(MFCreateSourceReaderFromMediaSource(source.Get(), nullptr, &reader));
    const DWORD video = DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
    OK(reader->GetCurrentMediaType(video, &type));
    UINT32 w = 0, h = 0; OK(MFGetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, &w, &h));
    int pictures = 0; std::vector<BYTE> last; std::string shows;
    const auto start = GetTickCount64();
    while (GetTickCount64() - start < ULONGLONG(seconds) * 1000) {
        DWORD flags = 0; ComPtr<IMFSample> sample; LONGLONG time;
        OK(reader->ReadSample(video, 0, nullptr, &flags, &time, &sample));
        if (flags & MF_SOURCE_READERF_ERROR) { std::printf("The camera reported an error\n"); return 1; }
        if (!sample) continue;
        ComPtr<IMFMediaBuffer> b; BYTE* data; DWORD size;
        OK(sample->ConvertToContiguousBuffer(&b));
        OK(b->Lock(&data, nullptr, &size));
        last.assign(data, data + size);
        b->Unlock();
        ++pictures;
    }
    if (last.size() >= size_t{w} * h) {
        const BYTE left = last[size_t{w} * 10 + 10], right = last[size_t{w} * 10 + w - 10];
        shows = left == 180 && right == 16 ? "pattern" : left >= 25 && left < 60 && left == right ? "card" : "live";
    }
    std::printf("%ux%u, %.1f pictures a second, showing: %s\n", w, h, pictures / double(seconds), shows.c_str());
    if (argc > 3) if (FILE* f; fopen_s(&f, argv[3], "wb") == 0) { fwrite(last.data(), 1, last.size(), f); fclose(f); }
    source->Shutdown();
    return !want.empty() && shows != want;
}
