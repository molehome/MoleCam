// Opens the installed camera through Windows, as a video-call app does, and reports what it shows.
//   molecam-probe [card|pattern|boxed|live] [seconds]    what it shows at the end; fails if that is not as expected
//   molecam-probe watch [seconds]                        a line each time that what it shows changes
// Then, in any order: "share" to join in while another app has it open, and name=... for a different camera.
#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "ids.h"
#include "image.h"
#include "stamp.h"

using Microsoft::WRL::ComPtr;
#define OK(x) do { const HRESULT h_ = (x); if (FAILED(h_)) { std::printf("%s = 0x%08lX\n", #x, h_); return 1; } } while (0)

// The test pattern is eight colour bars; "boxed" is the same from a 4:3 webcam, with black sides.
static bool Bars(const std::vector<BYTE>& p, UINT32 w, UINT32 h, UINT32 left, UINT32 width) {
    const auto near_ = [](int a, int b) { return std::abs(a - b) <= 5; };
    const UINT32 white = left + width / 16, red = (left + width * 11 / 16) & ~1u;
    const size_t chroma = size_t{w} * h + size_t{w} * (h / 8) + red;
    return near_(p[size_t{w} * (h / 4) + white], 180) && near_(p[size_t{w} * (h / 4) + red], 65) &&
           near_(p[chroma], 100) && near_(p[chroma + 1], 212);
}

// Every pixel of a card is known, so the row through its words is enough to say which it is.
static std::string Card(const std::vector<BYTE>& p, UINT32 w, UINT32 h) {
    static std::vector<molecam::Frame> cards;
    const size_t row = molecam::CardRow(h);
    if (cards.empty())
        for (UINT32 i = 1; i <= UINT32(molecam::Status::NoBlur); ++i) cards.push_back(molecam::DrawCard(molecam::Status(i), w, h));
    for (size_t i = 0; i < cards.size(); ++i)
        if (cards[i].nv12.size() <= p.size() && std::equal(p.begin() + ptrdiff_t(w * row), p.begin() + ptrdiff_t(w * (row + 1)), cards[i].nv12.begin() + ptrdiff_t(w * row)))
            return std::string("card: ") + molecam::CardText(molecam::Status(i + 1));
    return "";
}

static std::string Shows(const std::vector<BYTE>& p, UINT32 w, UINT32 h) {
    if (p.size() < size_t{w} * h * 3 / 2) return "nothing";
    if (Bars(p, w, h, 0, w)) return "pattern";
    if (Bars(p, w, h, w / 8, w * 3 / 4) && p[size_t{w} * (h / 4) + 10] == 16) return "boxed";
    if (std::all_of(p.begin(), p.begin() + size_t{w} * h, [](BYTE v) { return v == 16; })) return "black";
    const std::string card = Card(p, w, h);
    return card.empty() ? "live" : card;
}

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    const std::string want = argc > 1 ? argv[1] : "";
    const int seconds = argc > 2 ? atoi(argv[2]) : 5;
    bool share = false;
    std::wstring wanted = MOLECAM_CAMERA_NAME;
    for (int i = 3; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "share") share = true;
        if (arg.starts_with("name=")) wanted.assign(arg.begin() + 5, arg.end());
    }
    wchar_t self[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    molecam::UseCardPicture(std::filesystem::path(self).parent_path() / L"pictures");
    OK(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    OK(MFStartup(MF_VERSION));
    ComPtr<IMFAttributes> a;
    OK(MFCreateAttributes(&a, 1));
    OK(a->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID));
    IMFActivate** list = nullptr; UINT32 count = 0;
    OK(MFEnumDeviceSources(a.Get(), &list, &count));
    ComPtr<IMFActivate> ours;
    for (UINT32 i = 0; i < count; ++i) {
        PWSTR name = nullptr; UINT32 n;
        list[i]->GetAllocatedString(MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME, &name, &n);
        if (want.empty()) std::printf("Camera: %ls\n", name ? name : L"?");
        if (name && std::wstring(name).starts_with(wanted)) ours = list[i];
    }
    if (!ours) { std::printf("That camera is not in the list\n"); return 1; }
    ComPtr<IMFMediaSource> source; ComPtr<IMFSourceReader> reader; ComPtr<IMFMediaType> type;
    if (share) OK(ours->SetUINT32(MF_DEVSOURCE_ATTRIBUTE_FRAMESERVER_SHARE_MODE, 1));
    OK(ours->ActivateObject(IID_PPV_ARGS(&source)));
    OK(MFCreateSourceReaderFromMediaSource(source.Get(), nullptr, &reader));
    const DWORD video = DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
    OK(reader->GetCurrentMediaType(video, &type));
    UINT32 w = 0, h = 0; OK(MFGetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, &w, &h));

    int pictures = 0; std::string shows = "nothing"; std::vector<BYTE> last; std::vector<int> delays;
    ULONGLONG first = 0, longest = 0, previous = 0;
    const auto start = GetTickCount64();
    for (ULONGLONG now = start; now - start < ULONGLONG(seconds) * 1000;) {
        DWORD flags = 0; ComPtr<IMFSample> sample; LONGLONG time;
        OK(reader->ReadSample(video, 0, nullptr, &flags, &time, &sample));
        if (flags & MF_SOURCE_READERF_ERROR) { std::printf("The camera reported an error\n"); return 1; }
        now = GetTickCount64();
        if (!sample) continue;
        ComPtr<IMFMediaBuffer> b; BYTE* data; DWORD size;
        OK(sample->ConvertToContiguousBuffer(&b));
        OK(b->Lock(&data, nullptr, &size));
        last.assign(data, data + size);
        b->Unlock();
        const std::string shown = Shows(last, w, h);
        if (shown != shows && want == "watch") std::printf("%5.1fs %s\n", (now - start) / 1000.0, shown.c_str());
        if (shown != shows) { first = 0; pictures = 0; longest = 0; }  // the speed is for what it shows now
        shows = shown;
        if (!first) first = now; else { ++pictures; longest = std::max(longest, now - previous); }
        previous = now;
        const bool boxed = shown == "boxed"; UINT16 stamp;
        if ((boxed || shown == "pattern") && molecam::ReadStamp(last.data(), w, boxed ? w / 8 : 0, boxed ? w * 3 / 4 : w, h, stamp))
            delays.push_back(UINT16(molecam::StampNow() - stamp));
    }
    std::printf("%ux%u, %.1f pictures a second, longest gap %llu ms, showing: %s", w, h,
                previous > first ? pictures * 1000.0 / double(previous - first) : 0, longest, shows.c_str());
    if (!delays.empty()) {
        std::sort(delays.begin(), delays.end());
        std::printf(", delay %d ms (95%% under %d)", delays[delays.size() / 2], delays[delays.size() * 95 / 100]);
    }
    std::printf("\n");
    source->Shutdown();
    return !want.empty() && want != "watch" && !shows.starts_with(want);
}
