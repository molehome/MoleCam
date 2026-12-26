// Plugs fake webcams in and out:  fake_webcam add|remove "Test Webcam A"
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfvirtualcamera.h>
#include <wrl/client.h>

#include <cstdio>
#include <cwchar>

#include "ids.h"

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) return 2;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    MFStartup(MF_VERSION);
    Microsoft::WRL::ComPtr<IMFVirtualCamera> camera;
    HRESULT hr = MFCreateVirtualCamera(MFVirtualCameraType_SoftwareCameraSource, MFVirtualCameraLifetime_System,
                                       MFVirtualCameraAccess_CurrentUser, argv[2], MOLECAM_CLSID_WIDE, nullptr, 0, &camera);
    if (SUCCEEDED(hr)) hr = wcscmp(argv[1], L"add") ? camera->Remove() : camera->Start(nullptr);
    if (FAILED(hr)) std::printf("%ls %ls: 0x%08lX\n", argv[1], argv[2], hr);
    return FAILED(hr);
}
