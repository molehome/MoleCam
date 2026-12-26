// The tray icon and its menu.
#include <windows.h>
#include <mfapi.h>
#include <shellapi.h>

#include <string>
#include <thread>
#include <vector>

#include "engine.h"
#include "ids.h"
#include "label.h"
#include "log.h"
#include "registration.h"
#include "resource.h"
#include "update.h"
#include "updates.h"
#include "webcam.h"

using namespace molecam;

namespace {

constexpr UINT kTray = WM_APP + 1, kUpdated = WM_APP + 3;  // kAskInCall is between them
constexpr UINT_PTR kTimer = 1;
constexpr wchar_t kSettings[] = L"Software\\MoleCam";
constexpr wchar_t kRun[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
enum : UINT { kPause = 100, kStartup, kExit, kBlur, kGestures, kAllowVanish, kAllowZoom = 107, kAllowConfetti, kAllowHearts,
              kVanish, kFreeze, kReset, kConfetti, kHearts, kZap, kCard, kExplain, kRoom, kBlack, kLookDaily, kInstallUpdate, kLookNow, kFirstCamera = 1000 };

Engine engine;
std::vector<CameraInfo> listed;  // what the open menu shows
UINT taskbar_created;
Updates updates;
bool look_daily = false, offered = false;  // offered: the last bubble was about an update

std::wstring ReadSetting(const wchar_t* key, const wchar_t* name) {
    wchar_t value[1024];
    DWORD size = sizeof value;
    return RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_SZ, nullptr, value, &size) == ERROR_SUCCESS ? value : L"";
}

void WriteSetting(const wchar_t* key, const wchar_t* name, const std::wstring& value) {
    if (value.empty()) RegDeleteKeyValueW(HKEY_CURRENT_USER, key, name);
    else RegSetKeyValueW(HKEY_CURRENT_USER, key, name, REG_SZ, value.c_str(), DWORD((value.size() + 1) * sizeof(wchar_t)));
}

DWORD ReadNumber(const wchar_t* name, DWORD otherwise) {
    DWORD value = 0, size = sizeof value;
    return RegGetValueW(HKEY_CURRENT_USER, kSettings, name, RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS ? value : otherwise;
}

struct Choice { UINT command; const wchar_t* name; const wchar_t* text; bool& (*of)(Settings&); };
const Choice kChoices[] = {
    {kBlur, L"Blur", L"Blur background", [](Settings& s) -> bool& { return s.blur; }},
    {kGestures, L"Gestures", L"Turn gestures on", [](Settings& s) -> bool& { return s.gestures; }},
    {kAllowVanish, L"Vanish", L"Two fingers to temple: vanish", [](Settings& s) -> bool& { return s.allowed.vanish; }},
    {kAllowZoom, L"Zoom", L"Pinch both hands and stretch: zoom", [](Settings& s) -> bool& { return s.allowed.zoom; }},
    {kAllowConfetti, L"Confetti", L"Thumbs up: confetti", [](Settings& s) -> bool& { return s.allowed.confetti; }},
    {kAllowHearts, L"Hearts", L"Heart with both hands: hearts", [](Settings& s) -> bool& { return s.allowed.hearts; }},
    {kZap, L"Zap", L"Zap out of existence first", [](Settings& s) -> bool& { return s.zap; }},
    {kRoom, L"Room", L"Leave an empty room (part of it is made up)", [](Settings& s) -> bool& { return s.room; }},
    {kCard, L"Mole", L"Show the mole", [](Settings& s) -> bool& { return s.card; }},
    {kExplain, L"Explain", L"Show what it sees (writes hand positions to the log)", [](Settings& s) -> bool& { return s.explain; }},
};

Settings LoadSettings() {
    Settings s;
    for (const Choice& c : kChoices) { bool& on = c.of(s); on = ReadNumber(c.name, on) != 0; }
    return s;
}

std::wstring StartupCommand() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    return L"\"" + std::wstring(path) + L"\"";
}

bool OthersSeeMole() { const Settings s = engine.Chosen(); return s.card && !s.room; }

const wchar_t* Describe() {
    if (engine.EffectsFailed() && engine.Chosen().blur) return L"Blur could not start, so video is off. Reinstall, or turn blur off";
    if (engine.Paused()) return L"Video paused";
    if (!engine.Watched()) return L"Ready. The webcam is off until an app uses it";
    switch (engine.Now()) {
        case Status::Live:
            if (Motion* m = engine.Effects()) {
                const Report r = m->Now();
                if (r.empty) return L"Invisible. Others see an empty room";
                if (r.vanished) return OthersSeeMole() ? L"Invisible. Others see the mole" : L"Invisible. Others see black";
                if (r.frozen) return L"Frozen";
            }
            return L"Live";
        case Status::NoCamera: return L"No webcam found";
        case Status::CameraBusy: return L"The webcam is in use by another app";
        case Status::CameraBlocked: return L"Windows is blocking webcam access. See Settings > Privacy > Camera";
        case Status::Starting: return L"Starting the webcam";
        default: return L"The webcam stopped. Trying again";
    }
}

// Keeps the private label in step with what others can see.
void UpdateLabel() {
    static bool vanished = false, frozen = false;
    static uint64_t note = 0;
    static ULONGLONG note_until = 0;
    static std::wstring text;
    Motion* m = engine.Effects();
    if (!m) return;
    const Report r = m->Now();
    if (r.vanished != vanished) { vanished = r.vanished; Log(!vanished ? L"Back" : r.empty ? L"Vanished, leaving the room" : L"Vanished"); }
    if (r.frozen != frozen) { frozen = r.frozen; Log(frozen ? L"Frozen" : L"Unfrozen"); }
    static int parties = 0;
    if (r.parties != parties) { parties = r.parties; Log(L"Confetti or hearts"); }
    if (r.note_id != note) {
        note = r.note_id;
        text.assign(r.note.begin(), r.note.end());
        note_until = GetTickCount64() + 5000;
        Log(L"%ls", text.c_str());
    }
    if (!engine.Watched() || engine.Paused()) SetLabel(L"", false);
    else if (r.empty) SetLabel(L"INVISIBLE  \x00B7  others see an empty room  \x00B7  your mic is not affected", true);
    else if (r.vanished) SetLabel(OthersSeeMole() ? L"INVISIBLE  \x00B7  others see the mole  \x00B7  your mic is not affected"
                                                       : L"INVISIBLE  \x00B7  others see black  \x00B7  your mic is not affected", true);
    else if (r.frozen) SetLabel(L"FROZEN  \x00B7  others see a still picture  \x00B7  your mic is not affected", true);
    else if (!r.seen.empty() && engine.Chosen().explain) {
        // For working out why a gesture is not noticed. Numbers about hands, never a picture.
        static ULONGLONG said = 0;
        const std::wstring seen(r.seen.begin(), r.seen.end());
        SetLabel(seen, false);
        if (const ULONGLONG t = GetTickCount64(); t - said > 500 && !seen.starts_with(L"No hands")) { said = t; Log(L"Sees %ls", seen.c_str()); }
    }
    else if (GetTickCount64() < note_until) SetLabel(text, false);
    else if (r.zoom > 1.05f) { wchar_t z[32]; swprintf_s(z, L"ZOOM  %.1f\x00D7", r.zoom); SetLabel(z, false); }
    else SetLabel(L"", false);
}

NOTIFYICONDATAW Icon(HWND window) {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof n;
    n.hWnd = window;
    n.uID = 1;
    n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    n.uCallbackMessage = kTray;
    n.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APP));
    _snwprintf_s(n.szTip, _TRUNCATE, L"MoleCam\n%s", Describe());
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

// A bubble by the clock. Never during a call: it might be shared.
void Tell(HWND window, const std::wstring& title, const std::wstring& text, bool offer = false) {
    if (engine.Watched()) return;
    NOTIFYICONDATAW n = Icon(window);
    n.uFlags |= NIF_INFO;
    n.dwInfoFlags = NIIF_NONE;
    wcsncpy_s(n.szInfoTitle, title.c_str(), _TRUNCATE);
    wcsncpy_s(n.szInfo, text.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &n);
    offered = offer;
}

void InstallUpdate(HWND window) {
    static bool asking = false;
    const std::wstring version = Updates::Found();
    if (version.empty() || asking || updates.Busy()) return;
    if (engine.Watched()) return;  // the menu says why
    asking = true;
    const int yes = MessageBoxW(nullptr, (L"Install MoleCam " + version + L" now?\n\nIt downloads about 60 MB, then Windows asks for permission. Your camera stops for "
        L"a minute while it installs, and MoleCam starts again by itself.").c_str(), L"MoleCam", MB_OKCANCEL | MB_ICONQUESTION | MB_SETFOREGROUND);
    asking = false;
    if (yes != IDOK) return;
    Log(L"Fetching MoleCam %ls", version.c_str());
    if (updates.Start(window, kUpdated, Updates::kInstall)) Tell(window, L"MoleCam", L"Downloading MoleCam " + version + L"\x2026");
}

void UpdaterSaid(HWND window, int result, Updates::Ask ask) {
    updates.Done();
    const bool answered = result == kUpToDate || result == kUpdateFound;
    if (ask != Updates::kInstall) Updates::Looked(answered);
    if (ask == Updates::kInstall) {
        if (result == kUpToDate) return;  // Setup is on its way, and will close this program
        Log(L"The update was not installed: %d", result);
        Tell(window, L"MoleCam was not updated",
             result == kNoAnswer ? L"GitHub could not be reached, or the download stopped. Nothing was changed." :
             result == kNotGenuine ? L"The download was not genuine, so it was deleted. Nothing was changed." :
             result == kInCall ? L"An app is using the camera. Try again after your call." :
             result == kNotAllowed ? L"Windows was not given permission. Nothing was changed." : L"Something went wrong. Nothing was changed.");
        return;
    }
    if (!answered) Log(L"Looking for updates failed: %d", result);
    if (const std::wstring version = Updates::Found(); result == kUpdateFound && !version.empty()) {
        // Mention each version once, unless asked.
        if (ask == Updates::kQuietly && ReadSetting(kSettings, L"UpdateMentioned") == version) return;
        Log(L"MoleCam %ls is available", version.c_str());
        WriteSetting(kSettings, L"UpdateMentioned", version);
        Tell(window, L"MoleCam " + version + L" is available", L"Click here to install it, or use the menu later.", true);
    } else if (ask == Updates::kCheck) {
        Tell(window, L"MoleCam", result == kUpToDate ? L"You have the newest version, " + std::wstring(MOLECAM_VERSION_WIDE) + L"." :
                                 result == kNotGenuine ? std::wstring(L"The answer from GitHub was not genuine, so it was ignored.") : std::wstring(L"GitHub could not be reached. Try again later."));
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
    if (const std::wstring version = Updates::Found(); !version.empty()) {
        const bool wait = engine.Watched() || updates.Busy();
        AppendMenuW(menu, MF_STRING | (wait ? MF_GRAYED : 0), kInstallUpdate, (L"Install MoleCam " + version + (updates.Busy() ? L" (downloading)" : wait ? L" (after your call)" : L"\x2026")).c_str());
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (engine.Paused() ? MF_CHECKED : 0), kPause, L"Pause video");
    const Settings settings = engine.Chosen();
    const bool effects = engine.Effects() != nullptr;
    const auto tick = [&](HMENU to, UINT command) {
        for (const Choice& c : kChoices) {
            if (c.command != command) continue;
            Settings s = settings;
            AppendMenuW(to, MF_STRING | (c.of(s) ? MF_CHECKED : 0), c.command, c.text);
        }
    };
    HMENU gestures = CreatePopupMenu(), now = CreatePopupMenu(), away = CreatePopupMenu();
    tick(away, kZap);
    AppendMenuW(away, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(away, MF_STRING | (settings.card || settings.room ? 0 : MF_CHECKED), kBlack, L"Show black");
    tick(away, kCard);
    tick(away, kRoom);
    tick(gestures, kGestures);
    AppendMenuW(gestures, MF_SEPARATOR, 0, nullptr);
    for (UINT c : {kAllowVanish, kAllowZoom, kAllowConfetti, kAllowHearts}) tick(gestures, c);
    AppendMenuW(gestures, MF_SEPARATOR, 0, nullptr);
    tick(gestures, kExplain);
    const Report state = effects ? engine.Effects()->Now() : Report{};
    AppendMenuW(now, MF_STRING | (state.vanished ? MF_CHECKED : 0), kVanish, L"Vanish");
    AppendMenuW(now, MF_STRING | (state.frozen ? MF_CHECKED : 0), kFreeze, L"Freeze\tCtrl+Alt+Shift+F");
    AppendMenuW(now, MF_STRING, kConfetti, L"Confetti");
    AppendMenuW(now, MF_STRING, kHearts, L"Hearts");
    tick(menu, kBlur);
    AppendMenuW(menu, MF_POPUP | (effects ? 0 : MF_GRAYED), UINT_PTR(gestures), L"Gestures");
    AppendMenuW(menu, MF_POPUP | (effects ? 0 : MF_GRAYED), UINT_PTR(away), L"When I vanish");
    AppendMenuW(menu, MF_POPUP | (effects ? 0 : MF_GRAYED), UINT_PTR(now), L"Do it now");
    AppendMenuW(menu, MF_STRING | (effects ? 0 : MF_GRAYED), kReset, L"Back to normal\tCtrl+Alt+Shift+N");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_POPUP, UINT_PTR(cameras), L"Webcam");
    AppendMenuW(menu, MF_STRING | (ReadSetting(kRun, L"MoleCam").empty() ? 0 : MF_CHECKED), kStartup, L"Start with Windows");
    HMENU newer = CreatePopupMenu();
    AppendMenuW(newer, MF_STRING | (look_daily ? MF_CHECKED : 0), kLookDaily, L"Look for updates once a day");
    AppendMenuW(newer, MF_STRING | (updates.Busy() ? MF_GRAYED : 0), kLookNow, L"Look now");
    AppendMenuW(newer, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(newer, MF_STRING | MF_GRAYED, 0, L"This is MoleCam " MOLECAM_VERSION_WIDE);
    AppendMenuW(menu, MF_POPUP, UINT_PTR(newer), L"Updates");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kExit, L"Exit");
    SetForegroundWindow(window);  // otherwise clicking elsewhere does not close the menu
    TrackPopupMenuEx(menu, TPM_RIGHTBUTTON, at.x, at.y, window, nullptr);
    PostMessageW(window, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

void Choose(HWND window, UINT command) {
    if (command == kBlack || command == kCard || command == kRoom) {  // one of the three. Choosing the same one again means black
        Settings s = engine.Chosen();
        s.card = command == kCard && !s.card;
        s.room = command == kRoom && !s.room;
        for (const Choice& c : kChoices) {
            if (c.command != kCard && c.command != kRoom) continue;
            const DWORD value = c.of(s);
            RegSetKeyValueW(HKEY_CURRENT_USER, kSettings, c.name, REG_DWORD, &value, sizeof value);
        }
        engine.Use(s);
        ShowIcon(window, NIM_MODIFY);
        return;
    }
    for (const Choice& c : kChoices) {
        if (c.command != command) continue;
        Settings s = engine.Chosen();
        bool& on = c.of(s);
        on = !on;
        const DWORD value = on;
        RegSetKeyValueW(HKEY_CURRENT_USER, kSettings, c.name, REG_DWORD, &value, sizeof value);
        engine.Use(s);
        ShowIcon(window, NIM_MODIFY);
        return;
    }
    if (Motion* m = engine.Effects()) {
        if (command == kVanish) m->ToggleVanish();
        if (command == kFreeze) m->ToggleFreeze();
        if (command == kReset) m->Reset();
        if (command == kConfetti) m->Celebrate(Gesture::Confetti);
        if (command == kHearts) m->Celebrate(Gesture::Hearts);
    }
    if (command == kLookDaily) {
        const DWORD value = look_daily = !look_daily;
        RegSetKeyValueW(HKEY_CURRENT_USER, kSettings, L"LookForUpdates", REG_DWORD, &value, sizeof value);
    } else if (command == kLookNow) {
        updates.Start(window, kUpdated, Updates::kCheck);
    } else if (command == kInstallUpdate) {
        InstallUpdate(window);
    } else if (command == kPause) {
        engine.Pause(!engine.Paused());
    } else if (command == kStartup) {
        WriteSetting(kRun, L"MoleCam", ReadSetting(kRun, L"MoleCam").empty() ? StartupCommand() : L"");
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
            SetTimer(window, kTimer, 100, nullptr);
            for (auto [command, key] : {std::pair{kVanish, 'V'}, {kFreeze, 'F'}, {kReset, 'N'}})
                if (!RegisterHotKey(window, int(command), MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_NOREPEAT, UINT(key)))
                    Log(L"Another app already uses the shortcut Ctrl+Alt+Shift+%c", key);
            return 0;
        case WM_HOTKEY:
            // The shortcut is for when it matters, so it never waits for the zap.
            if (Motion* m = engine.Effects(); m && w == kVanish) m->ToggleVanish(true);
            else Choose(window, UINT(w));
            return 0;
        case WM_TIMER: {
            UpdateLabel();
            static const wchar_t* last = nullptr;
            // Once a day, a couple of minutes after starting, and never while the camera is in use.
            static const ULONGLONG began = GetTickCount64();
            static ULONGLONG tried = 0;
            if (const ULONGLONG t = GetTickCount64(); look_daily && t - began > 120'000 && t - tried > 60'000 && !engine.Watched() && !updates.Busy()) {
                tried = t;
                if (Updates::Due()) updates.Start(window, kUpdated, Updates::kQuietly);
            }
            if (const wchar_t* now = Describe(); now != last) { last = now; ShowIcon(window, NIM_MODIFY); }
            return 0;
        }
        case kTray:
            if (LOWORD(l) == WM_CONTEXTMENU || LOWORD(l) == NIN_SELECT || LOWORD(l) == NIN_KEYSELECT)
                ShowMenu(window, {short(LOWORD(w)), short(HIWORD(w))});
            if (LOWORD(l) == NIN_BALLOONUSERCLICK && offered) { offered = false; InstallUpdate(window); }
            return 0;
        case kAskInCall:
            return engine.Watched();
        case kUpdated:
            UpdaterSaid(window, int(w), Updates::Ask(l));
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
        swprintf_s(text, L"%s\n\nError 0x%08lX. Details are in %%LOCALAPPDATA%%\\MoleCam\\log.txt", what, hr);
        MessageBoxW(nullptr, text, L"MoleCam", MB_ICONERROR);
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
    const HANDLE only = CreateMutexW(nullptr, FALSE, L"MoleCam.Running");
    if (!only || GetLastError() == ERROR_ALREADY_EXISTS) return 0;

    engine.UseCamera(ReadSetting(kSettings, L"Camera"));
    engine.Use(LoadSettings());
    look_daily = ReadNumber(L"LookForUpdates", 1) != 0;
    HRESULT hr = engine.Start(Has(L"--test-pattern"));
    if (FAILED(hr)) return Fail(L"MoleCam could not start.", hr, quiet);
    if (FAILED(hr = AddCamera()))
        return Fail(L"Windows would not add the camera. Install MoleCam again, and check that camera access is on in "
                    L"Settings > Privacy & security > Camera.", hr, quiet);
    Log(L"Started, version %ls", MOLECAM_VERSION_WIDE);

    taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW type{};
    type.lpfnWndProc = Handle;
    type.hInstance = instance;
    type.lpszClassName = kTrayWindow;
    RegisterClassW(&type);
    if (!CreateWindowW(kTrayWindow, L"MoleCam", 0, 0, 0, 0, 0, nullptr, nullptr, instance, nullptr))
        return Fail(L"MoleCam could not start.", HRESULT_FROM_WIN32(GetLastError()), quiet);
    if (const std::wstring before = ReadSetting(kSettings, L"Version"); before != MOLECAM_VERSION_WIDE) {
        WriteSetting(kSettings, L"Version", MOLECAM_VERSION_WIDE);
        if (!before.empty() && !quiet) Tell(FindWindowW(kTrayWindow, nullptr), L"MoleCam", L"This is now MoleCam " MOLECAM_VERSION_WIDE L".");
    }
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
