#include "picture.h"

#include <commdlg.h>
#include <shlobj.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "log.h"

// Asked for by name, so that this program has no general way of making other Windows objects: some of those can go online.
extern "C" HRESULT WINAPI WICCreateImagingFactory_Proxy(UINT version, IWICImagingFactory** factory);

using Microsoft::WRL::ComPtr;

namespace molecam {
namespace {

constexpr UINT kWide = 1920, kHigh = 1080;
HANDLE chooser = nullptr;

std::wstring CopyPath() {
    PWSTR base = nullptr;
    std::wstring path;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &base))) path = std::wstring(base) + L"\\MoleCam";
    CoTaskMemFree(base);
    if (path.empty()) return path;
    CreateDirectoryW(path.c_str(), nullptr);
    return path + L"\\picture.nv12";
}

// Phones often store a picture on its side, with a note of which way up it goes.
WICBitmapTransformOptions Turn(IWICBitmapFrameDecode* frame) {
    ComPtr<IWICMetadataQueryReader> notes;
    PROPVARIANT value{};
    if (FAILED(frame->GetMetadataQueryReader(&notes)) || FAILED(notes->GetMetadataByName(L"/app1/ifd/{ushort=274}", &value)) || value.vt != VT_UI2)
        return WICBitmapTransformRotate0;
    switch (value.uiVal) {
        case 2: return WICBitmapTransformFlipHorizontal;
        case 3: return WICBitmapTransformRotate180;
        case 4: return WICBitmapTransformFlipVertical;
        case 5: return WICBitmapTransformOptions(WICBitmapTransformRotate270 | WICBitmapTransformFlipHorizontal);
        case 6: return WICBitmapTransformRotate90;
        case 7: return WICBitmapTransformOptions(WICBitmapTransformRotate90 | WICBitmapTransformFlipHorizontal);
        case 8: return WICBitmapTransformRotate270;
        default: return WICBitmapTransformRotate0;
    }
}

// Reads a PNG or JPEG, fills 1920x1080 with it, and turns it into the kind of picture a camera sends. See-through parts become black.
HRESULT Read(const wchar_t* file, std::vector<uint8_t>& nv12) {
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    HRESULT hr = WICCreateImagingFactory_Proxy(WINCODEC_SDK_VERSION1, &factory);
    if (SUCCEEDED(hr)) hr = factory->CreateDecoderFromFilename(file, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder);
    GUID kind{};
    if (SUCCEEDED(hr)) hr = decoder->GetContainerFormat(&kind);
    if (SUCCEEDED(hr) && kind != GUID_ContainerFormatPng && kind != GUID_ContainerFormatJpeg) hr = WINCODEC_ERR_UNKNOWNIMAGEFORMAT;
    if (SUCCEEDED(hr)) hr = decoder->GetFrame(0, &frame);
    UINT w = 0, h = 0;
    if (SUCCEEDED(hr)) hr = frame->GetSize(&w, &h);
    if (SUCCEEDED(hr) && (!w || !h || w > 30000 || h > 30000 || UINT64{w} * h > 200'000'000)) hr = WINCODEC_ERR_IMAGESIZEOUTOFRANGE;
    if (FAILED(hr)) return hr;

    // Smaller first, so that little has to be kept in memory when it is turned.
    const WICBitmapTransformOptions turn = Turn(frame.Get());
    const bool sideways = turn & WICBitmapTransformRotate90;  // which 270 has too
    const UINT to_w = sideways ? kHigh : kWide, to_h = sideways ? kWide : kHigh;
    const double k = std::max(double(to_w) / w, double(to_h) / h);
    const UINT sw = std::clamp(UINT(w * k + 0.5), to_w, to_w * 32), sh = std::clamp(UINT(h * k + 0.5), to_h, to_h * 32);
    ComPtr<IWICFormatConverter> plain;
    ComPtr<IWICBitmapScaler> scaled;
    ComPtr<IWICBitmapClipper> cut;
    ComPtr<IWICBitmap> kept;
    ComPtr<IWICBitmapFlipRotator> turned;
    const WICRect middle{INT((sw - to_w) / 2), INT((sh - to_h) / 2), INT(to_w), INT(to_h)};
    hr = factory->CreateFormatConverter(&plain);
    if (SUCCEEDED(hr)) hr = plain->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom);
    if (SUCCEEDED(hr)) hr = factory->CreateBitmapScaler(&scaled);
    if (SUCCEEDED(hr)) hr = scaled->Initialize(plain.Get(), sw, sh, WICBitmapInterpolationModeFant);
    if (SUCCEEDED(hr)) hr = factory->CreateBitmapClipper(&cut);
    if (SUCCEEDED(hr)) hr = cut->Initialize(scaled.Get(), &middle);
    if (SUCCEEDED(hr)) hr = factory->CreateBitmapFromSource(cut.Get(), WICBitmapCacheOnLoad, &kept);
    if (SUCCEEDED(hr)) hr = factory->CreateBitmapFlipRotator(&turned);
    if (SUCCEEDED(hr)) hr = turned->Initialize(kept.Get(), turn);
    std::vector<uint8_t> bgra(size_t{kWide} * kHigh * 4);
    if (SUCCEEDED(hr)) hr = turned->CopyPixels(nullptr, kWide * 4, UINT(bgra.size()), bgra.data());
    if (FAILED(hr)) return hr;

    nv12.resize(Nv12Size(kWide, kHigh));
    const auto at = [&](UINT x, UINT y) { return &bgra[(size_t{y} * kWide + x) * 4]; };
    for (UINT y = 0; y < kHigh; ++y)
        for (UINT x = 0; x < kWide; ++x) { const uint8_t* p = at(x, y); nv12[size_t{y} * kWide + x] = uint8_t(16.5f + 0.1826f * p[2] + 0.6142f * p[1] + 0.0620f * p[0]); }
    for (UINT y = 0; y < kHigh; y += 2)
        for (UINT x = 0; x < kWide; x += 2) {
            float c[3] = {};
            for (const uint8_t* p : {at(x, y), at(x + 1, y), at(x, y + 1), at(x + 1, y + 1)}) for (int i = 0; i < 3; ++i) c[i] += p[i] / 4.0f;
            uint8_t* uv = &nv12[size_t{kWide} * kHigh + size_t{y / 2} * kWide + x];
            uv[0] = uint8_t(128.5f - 0.1006f * c[2] - 0.3386f * c[1] + 0.4392f * c[0]);
            uv[1] = uint8_t(128.5f + 0.4392f * c[2] - 0.3989f * c[1] - 0.0403f * c[0]);
        }
    return S_OK;
}

// All of it or none of it: MoleCam may be reading the old one.
bool Keep(const std::vector<uint8_t>& nv12) {
    const std::wstring path = CopyPath(), half = path + L".new";
    if (path.empty()) return false;
    const HANDLE file = CreateFileW(half.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD wrote = 0;
    const bool whole = WriteFile(file, nv12.data(), DWORD(nv12.size()), &wrote, nullptr) && wrote == nv12.size();
    CloseHandle(file);
    if (whole && MoveFileExW(half.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(half.c_str());
    return false;
}

}  // namespace

Frame LoadOwnPicture() {
    const std::wstring path = CopyPath();
    return path.empty() ? Frame{} : LoadPicture(path, kWide, kHigh);
}

bool StartChoosingPicture() {
    if (chooser) return false;
    wchar_t path[1024];
    const DWORD n = GetModuleFileNameW(nullptr, path, DWORD(std::size(path)));
    if (!n || n >= std::size(path)) return false;
    std::wstring line = L"\"" + std::wstring(path, n) + L"\" " + kChoosePictureOption;
    STARTUPINFOW start{};
    start.cb = sizeof start;
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(path, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &process)) {
        Log(L"The picture window would not open: %lu", GetLastError());
        return false;
    }
    AllowSetForegroundWindow(process.dwProcessId);
    CloseHandle(process.hThread);
    chooser = process.hProcess;
    return true;
}

bool PictureChosen() {
    if (!chooser || WaitForSingleObject(chooser, 0) != WAIT_OBJECT_0) return false;
    DWORD code = 1;
    GetExitCodeProcess(chooser, &code);
    CloseHandle(chooser);
    chooser = nullptr;
    return code == 0;
}

void StopChoosingPicture() {
    if (!chooser) return;
    TerminateProcess(chooser, 1);
    CloseHandle(chooser);
    chooser = nullptr;
}

int ChoosePicture() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);  // as the file window needs
    wchar_t file[2048] = L"";
    OPENFILENAMEW ask{};
    ask.lStructSize = sizeof ask;
    ask.lpstrFilter = L"Pictures (PNG, JPEG)\0*.png;*.jpg;*.jpeg\0";
    ask.lpstrFile = file;
    ask.nMaxFile = DWORD(std::size(file));
    ask.lpstrTitle = L"Choose what others see";
    ask.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT | OFN_NONETWORKBUTTON;
    if (!GetOpenFileNameW(&ask)) return 1;  // they changed their mind
    std::vector<uint8_t> nv12;
    HRESULT hr;
    try { hr = Read(file, nv12); } catch (const std::exception&) { hr = E_OUTOFMEMORY; }
    if (SUCCEEDED(hr) && !Keep(nv12)) hr = E_FAIL;
    if (SUCCEEDED(hr)) return 0;
    Log(L"The picture could not be used: 0x%08lX", hr);  // not which one: its name is nobody's business
    MessageBoxW(nullptr, L"MoleCam could not use that file. Choose a PNG or JPEG picture.", L"MoleCam", MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);
    return 2;
}

}  // namespace molecam
