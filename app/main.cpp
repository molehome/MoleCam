// The tray icon and its menu.
#include <windows.h>
#include <mfapi.h>
#include <shellapi.h>

#include <string>
#include <thread>
#include <vector>

#include "engine.h"
#include "ids.h"
#include "log.h"
#include "registration.h"
#include "resource.h"
#include "webcam.h"

using namespace wcm;

namespace {

constexpr UINT kTray = WM_APP + 1;
constexpr UINT_PTR kTimer = 1;
constexpr wchar_t kSettings[] = L"Software\\WinCamMotion";
constexpr wchar_t kRun[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kWindow[] = L"WinCamMotionTray";
enum : UINT { kPause = 100, kStartup, kExit, kFirstCamera = 1000 };

Engine engine;
std::vector<CameraInfo> listed;  // what the open menu shows
UINT taskbar_created;

std::wstring ReadSetting(const wchar_t* key, const wchar_t* name) {
    wchar_t value[1024];
    DWORD size = sizeof value;
    return RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_SZ, nullptr, value, &size) == ERROR_SUCCESS ? value : L"";
}

void WriteSetting(const wchar_t* key, const wchar_t* name, const std::wstring& value) {
    if (value.empty()) RegDeleteKeyValueW(HKEY_CURRENT_USER, key, name);
    else RegSetKeyValueW(HKEY_CURRENT_USER, key, name, REG_SZ, value.c_str(), DWORD((value.size() + 1) * sizeof(wchar_t)));
}

std::wstring StartupCommand() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    return L"\"" + std::wstring(path) + L"\"";
}

const wchar_t* Describe() {
    if (engine.Paused()) return L"Video paused";
    if (!engine.Watched()) return L"Ready. The webcam is off until an app uses it";
    switch (engine.Now()) {
        case Status::Live: return L"Live";
        case Status::NoCamera: return L"No webcam found";
        case Status::CameraBusy: return L"The webcam is in use by another app";
        case Status::CameraBlocked: return L"Windows is blocking webcam access. See Settings > Privacy > Camera";
        case Status::Starting: return L"Starting the webcam";
        default: return L"The webcam stopped. Trying again";
    }
}

NOTIFYICONDATAW Icon(HWND window) {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof n;
    n.hWnd = window;
    n.uID = 1;
    n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    n.uCallbackMessage = kTray;
    n.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APP));
    swprintf_s(n.szTip, L"WinCam Motion\n%s", Describe());
    return n;
}

void ShowIcon(HWND window, DWORD action) {
    NOTIFYICONDATAW n = Icon(window);
    Shell_NotifyIconW(action, &n);
    if (action == NIM_ADD) {
        n.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &n);
    }
}

void ShowMenu(HWND window, POINT at) {
    HMENU menu = CreatePopupMenu(), cameras = CreatePopupMenu();
    listed = ListCameras();
    const std::wstring chosen = engine.Camera();
    bool found = false;
    for (const auto& c : listed) found |= c.id == chosen;
    AppendMenuW(cameras, MF_STRING | (found ? 0 : MF_CHECKED), kFirstCamera, L"Automatic");
    for (size_t i = 0; i < listed.size(); ++i)
        AppendMenuW(cameras, MF_STRING | (listed[i].id == chosen ? MF_CHECKED : 0), kFirstCamera + 1 + UINT(i), listed[i].name.c_str());

    AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, Describe());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (engine.Paused() ? MF_CHECKED : 0), kPause, L"Pause video");
    AppendMenuW(menu, MF_POPUP, UINT_PTR(cameras), L"Webcam");
    AppendMenuW(menu, MF_STRING | (ReadSetting(kRun, L"WinCamMotion").empty() ? 0 : MF_CHECKED), kStartup, L"Start with Windows");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kExit, L"Exit");
    SetForegroundWindow(window);  // otherwise clicking elsewhere does not close the menu
    TrackPopupMenuEx(menu, TPM_RIGHTBUTTON, at.x, at.y, window, nullptr);
    PostMessageW(window, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

void Choose(HWND window, UINT command) {
    if (command == kPause) {
        engine.Pause(!engine.Paused());
    } else if (command == kStartup) {
        WriteSetting(kRun, L"WinCamMotion", ReadSetting(kRun, L"WinCamMotion").empty() ? StartupCommand() : L"");
    } else if (command == kExit) {
        DestroyWindow(window);
        return;
    } else if (command >= kFirstCamera && command <= kFirstCamera + listed.size()) {
        const std::wstring id = command == kFirstCamera ? L"" : listed[command - kFirstCamera - 1].id;
        WriteSetting(kSettings, L"Camera", id);
        engine.UseCamera(id);
    }
    ShowIcon(window, NIM_MODIFY);
}

LRESULT CALLBACK Handle(HWND window, UINT message, WPARAM w, LPARAM l) {
    if (message == taskbar_created) {  // Explorer restarted and forgot our icon
        ShowIcon(window, NIM_ADD);
        return 0;
    }
    switch (message) {
        case WM_CREATE:
            ShowIcon(window, NIM_ADD);
            SetTimer(window, kTimer, 1000, nullptr);
            return 0;
        case WM_TIMER: {
            static const wchar_t* last = nullptr;
            if (const wchar_t* now = Describe(); now != last) { last = now; ShowIcon(window, NIM_MODIFY); }
            return 0;
        }
        case kTray:
            if (LOWORD(l) == WM_CONTEXTMENU || LOWORD(l) == NIN_SELECT || LOWORD(l) == NIN_KEYSELECT)
                ShowMenu(window, {short(LOWORD(w)), short(HIWORD(w))});
            return 0;
        case WM_COMMAND:
            Choose(window, LOWORD(w));
            return 0;
        case WM_DESTROY: {
            NOTIFYICONDATAW n = Icon(window);
            Shell_NotifyIconW(NIM_DELETE, &n);
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(window, message, w, l);
}

int Fail(const wchar_t* what, HRESULT hr, bool quiet) {
    Log(L"%ls: 0x%08lX", what, hr);
    if (!quiet) {
        wchar_t text[600];
        swprintf_s(text, L"%s\n\nError 0x%08lX. Details are in %%LOCALAPPDATA%%\\WinCamMotion\\log.txt", what, hr);
        MessageBoxW(nullptr, text, L"WinCam Motion", MB_ICONERROR);
    }
    return 1;
}

bool Has(const wchar_t* option) {
    int count = 0;
    LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &count);
    bool found = false;
    for (int i = 1; i < count; ++i) found |= _wcsicmp(args[i], option) == 0;
    LocalFree(args);
    return found;
}

int Main(HINSTANCE instance) {
    const bool quiet = Has(L"--quiet");
    if (Has(L"--unregister")) {
        const HRESULT hr = RemoveCamera();
        return FAILED(hr) ? Fail(L"The camera could not be removed.", hr, quiet) : 0;
    }
    const HANDLE only = CreateMutexW(nullptr, FALSE, L"WinCamMotion.Running");
    if (!only || GetLastError() == ERROR_ALREADY_EXISTS) return 0;

    engine.UseCamera(ReadSetting(kSettings, L"Camera"));
    HRESULT hr = engine.Start(Has(L"--test-pattern"));
    if (FAILED(hr)) return Fail(L"WinCam Motion could not start.", hr, quiet);
    if (FAILED(hr = AddCamera()))
        return Fail(L"Windows would not add the camera. Run install.ps1 as administrator, and check that camera access is on in "
                    L"Settings > Privacy & security > Camera.", hr, quiet);
    Log(L"Started");

    taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW type{};
    type.lpfnWndProc = Handle;
    type.hInstance = instance;
    type.lpszClassName = kWindow;
    RegisterClassW(&type);
    if (!CreateWindowW(kWindow, L"WinCam Motion", 0, 0, 0, 0, 0, nullptr, nullptr, instance, nullptr))
        return Fail(L"WinCam Motion could not start.", HRESULT_FROM_WIN32(GetLastError()), quiet);
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    // A webcam driver that has hung must not keep the app from closing.
    std::thread([] { Sleep(5000); Log(L"The webcam did not let go; closing anyway"); TerminateProcess(GetCurrentProcess(), 0); }).detach();
    engine.Stop();
    Log(L"Closed");
    return 0;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    MFStartup(MF_VERSION);
    const int result = Main(instance);
    engine.Stop();
    MFShutdown();
    CoUninitialize();
    return result;
}
