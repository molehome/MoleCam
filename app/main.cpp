// The tray icon, its menu and the settings window.
#include <windows.h>
#include <commctrl.h>
#include <mfapi.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "engine.h"
#include "ids.h"
#include "label.h"
#include "log.h"
#include "picture.h"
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

Engine engine;
HWND settings_window = nullptr;
std::vector<CameraInfo> listed;  // the webcams the settings window shows
UINT taskbar_created;
Updates updates;
bool blur_at_start = true;  // what the settings window shows. The menu changes only how it is now
bool look_daily = false, offered = false;  // offered: the last bubble was about an update
bool leaving = false;                      // MoleCam is being uninstalled
Updates::Ask asked = Updates::kQuietly;    // the last thing asked of the updater
std::wstring looked;                       // what came of it, for the settings window

struct Shortcut { UINT command; wchar_t key; int text; const wchar_t* says; bool ours; };
Shortcut shortcuts[] = {
    {kVanish, L'V', IDC_KEY_VANISH, L"Ctrl+Alt+Shift+V", false},
    {kFreeze, L'F', IDC_KEY_FREEZE, L"Ctrl+Alt+Shift+F", false},
    {kReset, L'N', IDC_KEY_RESET, L"Ctrl+Alt+Shift+N", false},
};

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

struct Choice { UINT command; const wchar_t* name; bool& (*of)(Settings&); };
const Choice kChoices[] = {
    {kGestures, L"Gestures", [](Settings& s) -> bool& { return s.gestures; }},
    {kAllowVanish, L"Vanish", [](Settings& s) -> bool& { return s.allowed.vanish; }},
    {kAllowZoom, L"Zoom", [](Settings& s) -> bool& { return s.allowed.zoom; }},
    {kAllowConfetti, L"Confetti", [](Settings& s) -> bool& { return s.allowed.confetti; }},
    {kAllowHearts, L"Hearts", [](Settings& s) -> bool& { return s.allowed.hearts; }},
    {kAllowApplause, L"Applause", [](Settings& s) -> bool& { return s.allowed.applause; }},
    {kExplain, L"Explain", [](Settings& s) -> bool& { return s.explain; }},
};

// The two lists under "When I vanish", as they are shown
const std::pair<Exit, const wchar_t*> kExits[] = {
    {Exit::Zap, L"Zap"}, {Exit::Fizzle, L"Fizzle"}, {Exit::Burrow, L"Burrow"}, {Exit::Plughole, L"Plughole"}, {Exit::Timber, L"Timber"},
    {Exit::Surprise, L"Surprise me"}, {Exit::None, L"No animation"},
};
const std::pair<After, const wchar_t*> kAfters[] = {
    {After::Black, L"Black"}, {After::Mole, L"The mole"}, {After::Room, L"An empty room"}, {After::Picture, L"My picture"},
};

Settings LoadSettings() {
    Settings s;
    s.blur = blur_at_start = ReadNumber(L"Blur", 1) != 0;
    // Up to 0.7, the empty room always came with the fizzle, and the rest with the zap.
    const bool zap = ReadNumber(L"Zap", 1) != 0, room = ReadNumber(L"Room", 0) != 0, mole = ReadNumber(L"Mole", 0) != 0;
    const DWORD exit = ReadNumber(L"Exit", DWORD(!zap ? Exit::None : room ? Exit::Fizzle : Exit::Zap));
    const DWORD after = ReadNumber(L"After", DWORD(room ? After::Room : mole ? After::Mole : After::Black));
    if (exit <= DWORD(Exit::Surprise)) s.exit = Exit(exit);
    if (after <= DWORD(After::Picture)) s.after = After(after);
    for (const Choice& c : kChoices) { bool& on = c.of(s); on = ReadNumber(c.name, on) != 0; }
    return s;
}

std::wstring StartupCommand() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    return L"\"" + std::wstring(path) + L"\"";
}

void WriteNumber(const wchar_t* name, DWORD value) { RegSetKeyValueW(HKEY_CURRENT_USER, kSettings, name, REG_DWORD, &value, sizeof value); }

const wchar_t* Describe() {
    if (engine.EffectsFailed() && engine.Chosen().blur) return L"Blur could not start, so video is off. Reinstall, or turn blur off";
    if (engine.Paused()) return L"Video paused";
    if (!engine.Watched()) return L"Ready. The webcam is off until an app uses it";
    switch (engine.Now()) {
        case Status::Live:
            if (engine.Black()) return L"Invisible. Others see black";
            if (Motion* m = engine.Effects()) {
                const Report r = m->Now();
                if (r.vanished) return r.sees == After::Room ? L"Invisible. Others see an empty room" : r.sees == After::Mole ? L"Invisible. Others see the mole" :
                                       r.sees == After::Picture ? L"Invisible. Others see your picture" : L"Invisible. Others see black";
                if (r.frozen) return L"Frozen";
            }
            return L"Live";
        case Status::NoCamera: return L"No webcam found";
        case Status::CameraBusy: return L"The webcam is in use by another app";
        case Status::CameraBlocked: return L"Windows is blocking webcam access. See Windows Settings > Privacy > Camera";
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
    // If the vanish shortcut would do nothing, say so at the start of each call, while there is still time.
    static ULONGLONG call_began = 0;
    if (!engine.Watched()) call_began = 0;
    else if (!call_began) call_began = GetTickCount64();
    const bool warn = call_began && !shortcuts[0].ours && GetTickCount64() - call_began < 10'000;
    static const wchar_t kWarning[] = L"CTRL+ALT+SHIFT+V WILL NOT HIDE YOU  \x00B7  another app uses it  \x00B7  use the tray menu";
    Motion* m = engine.Effects();
    if (!m) {
        const bool black = engine.Watched() && !engine.Paused() && engine.Black();
        SetLabel(black ? L"INVISIBLE  \x00B7  others see black  \x00B7  your mic is not affected" : warn ? kWarning : L"", black || warn);
        return;
    }
    const Report r = m->Now();
    if (r.vanished != vanished) { vanished = r.vanished; Log(!vanished ? L"Back" : r.empty ? L"Vanished, leaving the room" : L"Vanished"); }
    if (r.frozen != frozen) { frozen = r.frozen; Log(frozen ? L"Frozen" : L"Unfrozen"); }
    static int parties = 0;
    if (r.parties != parties) { parties = r.parties; Log(L"Confetti, hearts or applause"); }
    if (r.note_id != note) {
        note = r.note_id;
        text.assign(r.note.begin(), r.note.end());
        note_until = GetTickCount64() + 5000;
        Log(L"%ls", text.c_str());
    }
    if (!engine.Watched() || engine.Paused()) SetLabel(L"", false);
    else if (r.vanished) SetLabel(std::wstring(L"INVISIBLE  \x00B7  others see ") + (r.sees == After::Room ? L"an empty room" : r.sees == After::Mole ? L"the mole" :
                                  r.sees == After::Picture ? L"your picture" : L"black") + L"  \x00B7  your mic is not affected", true);
    else if (r.frozen) SetLabel(L"FROZEN  \x00B7  others see a still picture  \x00B7  your mic is not affected", true);
    else if (warn) SetLabel(kWarning, true);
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

// Takes the shortcuts that are free. Asked again every few seconds, in case another app lets go of one.
void TakeShortcuts(HWND window) {
    static bool first = true;
    for (Shortcut& s : shortcuts) {
        if (s.ours) continue;
        s.ours = RegisterHotKey(window, int(s.command), MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_NOREPEAT, UINT(s.key)) != FALSE;
        if (s.ours && !first) Log(L"The shortcut Ctrl+Alt+Shift+%c works now", s.key);
        if (!s.ours && first) Log(L"Another app already uses the shortcut Ctrl+Alt+Shift+%c", s.key);
    }
    if (first && !shortcuts[0].ours)
        Tell(window, L"The vanish shortcut will not work", L"Another app uses Ctrl+Alt+Shift+V. Until you close it, vanish from the tray menu.");
    first = false;
}

bool Ask(HWND window, Updates::Ask what) {
    if (!updates.Start(window, kUpdated, what)) return false;
    asked = what;
    looked.clear();
    return true;
}

void InstallUpdate(HWND window) {
    static bool asking = false;
    const std::wstring version = Updates::Found();
    if (version.empty() || asking || updates.Busy()) return;
    if (engine.Watched()) return;  // the settings window says why
    asking = true;
    const int yes = MessageBoxW(nullptr, (L"Install MoleCam " + version + L" now?\n\nIt downloads about 60 MB, then Windows asks for permission. Your camera stops for "
        L"a minute while it installs, and MoleCam starts again by itself.").c_str(), L"MoleCam", MB_OKCANCEL | MB_ICONQUESTION | MB_SETFOREGROUND);
    asking = false;
    if (yes != IDOK) return;
    Log(L"Fetching MoleCam %ls", version.c_str());
    if (Ask(window, Updates::kInstall)) Tell(window, L"MoleCam", L"Downloading MoleCam " + version + L"\x2026");
}

void UpdaterSaid(HWND window, int result, Updates::Ask ask) {
    updates.Done();
    const bool answered = result == kUpToDate || result == kUpdateFound;
    if (ask != Updates::kInstall) Updates::Looked(answered);
    if (ask == Updates::kInstall) {
        if (result == kUpToDate) return;  // Setup will have closed this program by then
        Log(L"The update was not installed: %d", result);
        looked = result == kNoAnswer ? L"The download stopped." : result == kNotGenuine ? L"Not genuine, so refused." :
                 result == kInCall ? L"Try again after your call." : result == kNotAllowed ? L"Permission was refused." :
                 result == kRemoved ? L"Antivirus may have removed it." : result == kNotFinished ? L"The update did not finish." : L"That did not work.";
        Tell(window, L"MoleCam was not updated",
             result == kNoAnswer ? L"GitHub could not be reached, or the download stopped. Nothing was changed." :
             result == kNotGenuine ? L"The download was not genuine, so it was deleted. Nothing was changed." :
             result == kInCall ? L"An app is using the camera. Try again after your call." :
             result == kNotAllowed ? L"Windows was not given permission. Nothing was changed." :
             result == kRemoved ? L"The download disappeared before it could be installed. Your antivirus may have removed it. Nothing was changed." :
             result == kNotFinished ? L"The update did not finish. Try again from Settings." : L"Something went wrong. Nothing was changed.");
        return;
    }
    if (!answered) Log(L"Looking for updates failed: %d", result);
    if (ask == Updates::kCheck)
        looked = result == kUpToDate ? L"You have the newest version." : result == kNotGenuine ? L"The answer was not genuine." : answered ? L"" : L"Could not check. Try later.";
    if (const std::wstring version = Updates::Found(); result == kUpdateFound && !version.empty()) {
        // Mention each version once, unless asked.
        if (ask == Updates::kQuietly && ReadSetting(kSettings, L"UpdateMentioned") == version) return;
        Log(L"MoleCam %ls is available", version.c_str());
        WriteSetting(kSettings, L"UpdateMentioned", version);
        Tell(window, L"MoleCam " + version + L" is available", L"Click here to install it, or find it in Settings later.", true);
    } else if (ask == Updates::kCheck) {
        Tell(window, L"MoleCam", result == kUpToDate ? L"You have the newest version, " + std::wstring(MOLECAM_VERSION_WIDE) + L"." :
                                 result == kNotGenuine ? std::wstring(L"The answer from GitHub was not genuine, so it was ignored.") : std::wstring(L"The newest release could not be checked. Try again later."));
    }
}

// An update closed MoleCam and then did not finish. The updater opened it again, and left word of it. True if there was any.
bool SayUpdateFailed(HWND window) {
    const std::wstring version = ReadSetting(kSettings, kUpdateFailed);
    if (version.empty()) return false;
    WriteSetting(kSettings, kUpdateFailed, L"");
    Log(L"The update to %ls did not finish", version.c_str());
    looked = L"The update did not finish.";
    const bool again = !Updates::Found().empty();  // not if the app itself was replaced before it stopped
    Tell(window, L"MoleCam was not updated", again ? L"The update to MoleCam " + version + L" did not finish. Click here to try again, or find it in Settings later." :
         L"The update to MoleCam " + version + L" did not finish. Please install it again from molecam.fyi.", again);
    return true;
}

void ShowMenu(HWND window, POINT at) {
    HMENU menu = CreatePopupMenu();
    Motion* m = engine.Effects();
    const Report r = m ? m->Now() : Report{};
    const auto keys = [](UINT command) -> std::wstring {
        for (const Shortcut& s : shortcuts) if (s.command == command && s.ours) return std::wstring(L"\t") + s.says;
        return {};
    };
    const UINT needs_effects = m ? 0 : MF_GRAYED;
    AppendMenuW(menu, MF_STRING, kVanish, ((r.vanished || engine.Black() ? L"Come &back" : L"&Vanish") + keys(kVanish)).c_str());
    AppendMenuW(menu, MF_STRING | needs_effects, kFreeze, ((r.frozen ? L"Un&freeze" : L"&Freeze") + keys(kFreeze)).c_str());
    AppendMenuW(menu, MF_STRING | needs_effects, kConfetti, L"Confe&tti");
    AppendMenuW(menu, MF_STRING | needs_effects, kHearts, L"&Hearts");
    AppendMenuW(menu, MF_STRING | needs_effects, kApplause, L"&Applause");
    AppendMenuW(menu, MF_STRING | needs_effects, kReset, (L"Back to &normal" + keys(kReset)).c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (engine.Chosen().blur ? MF_CHECKED : 0), kBlurNow, L"Blur bac&kground");
    AppendMenuW(menu, MF_STRING | (engine.Paused() ? MF_CHECKED : 0), kPause, L"&Pause video");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kOpenSettings, L"&Settings");
    AppendMenuW(menu, MF_STRING, kExit, L"&Close MoleCam");
    SetForegroundWindow(window);  // otherwise clicking elsewhere does not close the menu
    TrackPopupMenuEx(menu, TPM_RIGHTBUTTON, at.x, at.y, window, nullptr);
    PostMessageW(window, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

void ListWebcams(HWND dialog) {
    listed = ListCameras();
    const std::wstring chosen = engine.Camera();
    const HWND list = GetDlgItem(dialog, kFirstCamera);
    SendMessageW(list, CB_RESETCONTENT, 0, 0);
    SendMessageW(list, CB_ADDSTRING, 0, LPARAM(L"Automatic"));
    size_t now = 0;
    for (size_t i = 0; i < listed.size(); ++i) {
        SendMessageW(list, CB_ADDSTRING, 0, LPARAM(listed[i].name.c_str()));
        if (listed[i].id == chosen) now = i + 1;
    }
    SendMessageW(list, CB_SETCURSEL, now, 0);
}

// Makes the settings window show how things are now. Called often, so it touches only what has changed.
void RefreshSettings() {
    const HWND dialog = settings_window;
    if (!dialog) return;
    const auto say = [&](int id, const std::wstring& text) {
        wchar_t now[256];
        GetDlgItemTextW(dialog, id, now, int(std::size(now)));
        if (text != now) SetDlgItemTextW(dialog, id, text.c_str());
    };
    const auto tick = [&](int id, bool on) {
        if ((IsDlgButtonChecked(dialog, id) == BST_CHECKED) != on) CheckDlgButton(dialog, id, on ? BST_CHECKED : BST_UNCHECKED);
    };
    const auto allow = [&](int id, bool on) {
        const HWND control = GetDlgItem(dialog, id);
        if ((IsWindowEnabled(control) != FALSE) == on) return;
        if (!on && GetFocus() == control) SendMessageW(dialog, WM_NEXTDLGCTL, WPARAM(GetDlgItem(dialog, IDCANCEL)), TRUE);  // or the keyboard is lost
        EnableWindow(control, on);
    };
    Settings s = engine.Chosen();
    const bool effects = engine.Effects() != nullptr;
    say(IDC_STATUS, Describe());
    for (const Choice& c : kChoices) tick(int(c.command), c.of(s));
    tick(kBlur, blur_at_start);
    const auto pick = [&](int id, const auto& all, auto now) {  // but not while the list is open
        const HWND list = GetDlgItem(dialog, id);
        const auto found = std::find_if(std::begin(all), std::end(all), [&](const auto& one) { return one.first == now; });
        const LRESULT want = found - std::begin(all);
        if (!SendMessageW(list, CB_GETDROPPEDSTATE, 0, 0) && SendMessageW(list, CB_GETCURSEL, 0, 0) != want) SendMessageW(list, CB_SETCURSEL, want, 0);
    };
    pick(IDC_EXIT, kExits, s.exit);
    pick(IDC_AFTER, kAfters, s.after);
    say(IDC_AFTER_NOTE, s.after == After::Room ? L"Part of it is made up" : L"");
    tick(kStartup, !ReadSetting(kRun, L"MoleCam").empty());
    tick(kLookDaily, look_daily);
    for (int id : {kGestures, IDC_EXIT, IDC_AFTER, kChoosePicture}) allow(id, effects);
    for (int id : {kAllowVanish, kAllowZoom, kAllowConfetti, kAllowHearts, kAllowApplause, kExplain}) allow(id, effects && s.gestures);

    const std::wstring version = Updates::Found();
    const bool newer = !version.empty(), busy = updates.Busy(), wait = newer && engine.Watched();
    say(IDC_VERSION, L"This is version " MOLECAM_VERSION_WIDE L"\n" + (
        busy && asked == Updates::kInstall ? L"Downloading " + version + L"\x2026" :
        busy && asked == Updates::kCheck ? std::wstring(L"Looking\x2026") :
        !looked.empty() ? looked :
        newer ? version + (wait ? L" is ready after your call" : L" is available") : std::wstring()));
    for (const Shortcut& k : shortcuts) say(k.text, k.ours ? k.says : L"Used by another app");
    allow(kLookNow, !busy);
    allow(kInstallUpdate, !busy && !wait);
    if ((GetWindowLongW(GetDlgItem(dialog, kInstallUpdate), GWL_STYLE) & WS_VISIBLE ? true : false) != newer) {
        ShowWindow(GetDlgItem(dialog, kInstallUpdate), newer ? SW_SHOW : SW_HIDE);
        ShowWindow(GetDlgItem(dialog, kLookNow), newer ? SW_HIDE : SW_SHOW);
    }
}

INT_PTR CALLBACK HandleSettings(HWND dialog, UINT message, WPARAM w, LPARAM) {
    switch (message) {
        case WM_INITDIALOG: {
            settings_window = dialog;
            const HINSTANCE instance = GetModuleHandleW(nullptr);
            for (auto [which, size] : {std::pair{ICON_BIG, SM_CXICON}, {ICON_SMALL, SM_CXSMICON}})
                SendMessageW(dialog, WM_SETICON, WPARAM(which), LPARAM(LoadImageW(instance, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
                             GetSystemMetrics(size), GetSystemMetrics(size), LR_SHARED)));
            ListWebcams(dialog);
            for (const auto& [exit, name] : kExits) SendDlgItemMessageW(dialog, IDC_EXIT, CB_ADDSTRING, 0, LPARAM(name));
            for (const auto& [after, name] : kAfters) SendDlgItemMessageW(dialog, IDC_AFTER, CB_ADDSTRING, 0, LPARAM(name));
            RefreshSettings();
            return TRUE;
        }
        case WM_COMMAND: {
            const UINT id = LOWORD(w), what = HIWORD(w);
            const HWND tray = FindWindowW(kTrayWindow, nullptr);
            if (id == IDCANCEL) DestroyWindow(dialog);
            else if (id == kFirstCamera) {
                if (what == CBN_DROPDOWN) ListWebcams(dialog);  // one may have been plugged in
                if (what != CBN_SELCHANGE) return TRUE;
                const LRESULT picked = SendDlgItemMessageW(dialog, kFirstCamera, CB_GETCURSEL, 0, 0);
                if (picked >= 0) SendMessageW(tray, WM_COMMAND, WPARAM(kFirstCamera + picked), 0);
            } else if (id == IDC_EXIT || id == IDC_AFTER) {
                if (what != CBN_SELCHANGE) return TRUE;
                const LRESULT picked = SendDlgItemMessageW(dialog, int(id), CB_GETCURSEL, 0, 0);
                if (id == IDC_EXIT && picked >= 0 && picked < LRESULT(std::size(kExits))) SendMessageW(tray, WM_COMMAND, kFirstExit + UINT(kExits[picked].first), 0);
                if (id == IDC_AFTER && picked >= 0 && picked < LRESULT(std::size(kAfters))) SendMessageW(tray, WM_COMMAND, kFirstAfter + UINT(kAfters[picked].first), 0);
            } else if (((id >= kPause && id <= kLookNow) || id == kChoosePicture) && what == BN_CLICKED) {
                SendMessageW(tray, WM_COMMAND, id, 0);
            }
            RefreshSettings();
            return TRUE;
        }
        case WM_DESTROY:
            settings_window = nullptr;
            return TRUE;
    }
    return FALSE;
}

// In the middle of the screen the mouse is on. It can then be moved anywhere, and stays open until it is closed.
void OpenSettings() {
    if (settings_window) {
        if (IsIconic(settings_window)) ShowWindow(settings_window, SW_RESTORE);
        SetForegroundWindow(settings_window);
        return;
    }
    const HWND dialog = CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), nullptr, HandleSettings, 0);
    if (!dialog) { Log(L"The settings window would not open: %lu", GetLastError()); return; }
    POINT mouse{};
    GetCursorPos(&mouse);
    MONITORINFO screen{sizeof screen};
    GetMonitorInfoW(MonitorFromPoint(mouse, MONITOR_DEFAULTTOPRIMARY), &screen);
    for (int i = 0; i < 2; ++i) {  // twice, because it changes size on a screen with another scale
        RECT r;
        GetWindowRect(dialog, &r);
        const RECT& a = screen.rcWork;
        SetWindowPos(dialog, nullptr, a.left + (a.right - a.left - (r.right - r.left)) / 2, a.top + (a.bottom - a.top - (r.bottom - r.top)) / 2, 0, 0,
                     SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    ShowWindow(dialog, SW_SHOWNORMAL);
    SetForegroundWindow(dialog);
}

// The second process has closed with a new picture.
void UseChosenPicture(HWND window) {
    Frame picture = LoadOwnPicture();
    if (picture.nv12.empty()) return;
    engine.UsePicture(std::move(picture));
    Settings s = engine.Chosen();
    WriteNumber(L"After", DWORD(s.after = After::Picture));
    engine.Use(s);
    Log(L"A picture was chosen");
    ShowIcon(window, NIM_MODIFY);
}

void Choose(HWND window, UINT command) {
    if (command == kChoosePicture || (command == kFirstAfter + UINT(After::Picture) && !engine.HasPicture())) {
        if (PictureChosen()) UseChosenPicture(window);  // the last one may have closed a moment ago
        StartChoosingPicture();  // which changes nothing until there is one: see UseChosenPicture
        return;
    }
    if (command >= kFirstExit && command <= kFirstAfter + UINT(After::Picture)) {
        Settings s = engine.Chosen();
        if (command >= kFirstAfter) WriteNumber(L"After", DWORD(s.after = After(command - kFirstAfter)));
        else if (command <= kFirstExit + UINT(Exit::Surprise)) WriteNumber(L"Exit", DWORD(s.exit = Exit(command - kFirstExit)));
        engine.Use(s);
        ShowIcon(window, NIM_MODIFY);
        return;
    }
    if (command == kBlur || command == kBlurNow) {
        Settings s = engine.Chosen();
        if (command == kBlurNow) s.blur = !s.blur;
        else WriteNumber(L"Blur", s.blur = blur_at_start = !blur_at_start);  // and from now on too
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
        if (command == kApplause) m->Celebrate(Gesture::Applause);
    } else if (command == kVanish) {
        engine.ToggleBlack();
    } else if (command == kReset) {
        engine.ClearBlack();
    }
    if (command == kLookDaily) {
        const DWORD value = look_daily = !look_daily;
        RegSetKeyValueW(HKEY_CURRENT_USER, kSettings, L"LookForUpdates", REG_DWORD, &value, sizeof value);
    } else if (command == kLookNow) {
        Ask(window, Updates::kCheck);
    } else if (command == kInstallUpdate) {
        InstallUpdate(window);
    } else if (command == kOpenSettings) {
        OpenSettings();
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
            TakeShortcuts(window);
            return 0;
        case WM_HOTKEY:
            // The shortcut is for when it matters, so it never waits for an animation.
            if (w == kVanish) { engine.ToggleBlack(); ShowIcon(window, NIM_MODIFY); }
            else Choose(window, UINT(w));
            return 0;
        case WM_TIMER: {
            if (PictureChosen()) UseChosenPicture(window);
            UpdateLabel();
            static ULONGLONG keys_at = 0;
            if (const ULONGLONG t = GetTickCount64(); t - keys_at > 5000) { keys_at = t; TakeShortcuts(window); }
            static const wchar_t* last = nullptr;
            // Once a day, a couple of minutes after starting, and never while the camera is in use.
            static const ULONGLONG began = GetTickCount64();
            static ULONGLONG tried = 0;
            if (const ULONGLONG t = GetTickCount64(); look_daily && t - began > 120'000 && t - tried > 60'000 && !engine.Watched() && !updates.Busy()) {
                tried = t;
                if (Updates::Due()) Ask(window, Updates::kQuietly);
            }
            if (const wchar_t* now = Describe(); now != last) { last = now; ShowIcon(window, NIM_MODIFY); }
            RefreshSettings();
            return 0;
        }
        case kTray:
            if (LOWORD(l) == WM_CONTEXTMENU || LOWORD(l) == NIN_SELECT || LOWORD(l) == NIN_KEYSELECT)
                ShowMenu(window, {short(LOWORD(w)), short(HIWORD(w))});
            if (LOWORD(l) == NIN_BALLOONUSERCLICK && offered) { offered = false; InstallUpdate(window); }
            return 0;
        case kAskInCall:
            return engine.Watched();
        case kLeave:
            leaving = true;
            DestroyWindow(window);
            return 0;
        case kUpdated:
            UpdaterSaid(window, int(w), Updates::Ask(l));
            return 0;
        case WM_COMMAND:
            Choose(window, LOWORD(w));
            return 0;
        case WM_DESTROY: {
            if (settings_window) DestroyWindow(settings_window);
            StopChoosingPicture();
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

// Takes away everything that MoleCam keeps for this person: the camera in their list, their settings, and the log and picture. For uninstalling.
HRESULT Forget() {
    const HRESULT hr = RemoveCamera();
    RegDeleteKeyValueW(HKEY_CURRENT_USER, kRun, L"MoleCam");
    RegDeleteTreeW(HKEY_CURRENT_USER, kSettings);
    PWSTR base = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &base))) {
        std::error_code ignored;
        std::filesystem::remove_all(std::filesystem::path(base) / L"MoleCam", ignored);
    }
    CoTaskMemFree(base);
    return hr;
}

int Main(HINSTANCE instance) {
    const bool quiet = Has(L"--quiet");
    if (Has(L"--forget")) return FAILED(Forget()) ? 1 : 0;  // logs nothing, or there would be a log again
    if (Has(L"--start-with-windows")) {  // from Setup, unless that was unticked. Setup runs as an administrator, who may be another person, so it asks us
        WriteSetting(kRun, L"MoleCam", StartupCommand());
        return 0;
    }
    const HANDLE only = CreateMutexW(nullptr, FALSE, L"MoleCam.Running");
    if (!only || GetLastError() == ERROR_ALREADY_EXISTS) return 0;

    engine.UseCamera(ReadSetting(kSettings, L"Camera"));
    engine.UsePicture(LoadOwnPicture());
    engine.Use(LoadSettings());
    look_daily = ReadNumber(L"LookForUpdates", 1) != 0;
    HRESULT hr = engine.Start(Has(L"--test-pattern"));
    if (FAILED(hr)) return Fail(L"MoleCam could not start.", hr, quiet);
    if (FAILED(hr = AddCamera()))
        return Fail(L"Windows would not add the camera. Install MoleCam again, and check that camera access is on in "
                    L"Settings > Privacy & security > Camera.", hr, quiet);
    Log(L"Started, version %ls", MOLECAM_VERSION_WIDE);

    const INITCOMMONCONTROLSEX controls{sizeof controls, ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW type{};
    type.lpfnWndProc = Handle;
    type.hInstance = instance;
    type.lpszClassName = kTrayWindow;
    RegisterClassW(&type);
    if (!CreateWindowW(kTrayWindow, L"MoleCam", 0, 0, 0, 0, 0, nullptr, nullptr, instance, nullptr))
        return Fail(L"MoleCam could not start.", HRESULT_FROM_WIN32(GetLastError()), quiet);
    const bool failed = SayUpdateFailed(FindWindowW(kTrayWindow, nullptr));
    if (const std::wstring before = ReadSetting(kSettings, L"Version"); before != MOLECAM_VERSION_WIDE) {
        WriteSetting(kSettings, L"Version", MOLECAM_VERSION_WIDE);
        if (!before.empty() && !quiet && !failed) Tell(FindWindowW(kTrayWindow, nullptr), L"MoleCam", L"This is now MoleCam " MOLECAM_VERSION_WIDE L".");
        // The Microsoft Store installs without showing anything, so this is where those people hear of it
        if (before.empty() && !quiet && !failed && !ReadSetting(kRun, L"MoleCam").empty())
            Tell(FindWindowW(kTrayWindow, nullptr), L"MoleCam is ready", L"It starts with Windows, and looks for updates once a day. You can turn either off in Settings.");
    }
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (settings_window && IsDialogMessageW(settings_window, &message)) continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (leaving) Forget();  // first, in case the next part does not end well
    // A webcam driver that has hung must not keep the app from closing.
    std::thread([] { Sleep(5000); Log(L"The webcam did not let go; closing anyway"); TerminateProcess(GetCurrentProcess(), 0); }).detach();
    engine.Stop();
    Log(L"Closed");
    return 0;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    if (Has(kChoosePictureOption)) return ChoosePicture();  // before anything to do with the camera
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    MFStartup(MF_VERSION);
    const int result = Main(instance);
    engine.Stop();
    MFShutdown();
    CoUninitialize();
    return result;
}
