// What the app and the updater say to each other. The app has no network code, so it asks MoleCamUpdate.exe.
#pragma once
#include <windows.h>

namespace molecam {

// What MoleCamUpdate.exe returns
enum UpdateResult : int {
    kUpToDate = 0,
    kNoAnswer = 1,       // no network, or GitHub did not answer
    kNotGenuine = 2,     // the signature or the file is wrong
    kInCall = 3,
    kNotAllowed = 4,     // the person said no to Windows' question
    kFailed = 5,
    kRemoved = 6,        // the download is gone or locked away, which is what antivirus does
    kUpdateFound = 10,   // and its version is in HKCU\Software\MoleCam, UpdateFound
};

constexpr wchar_t kTrayWindow[] = L"MoleCamTray";
constexpr UINT kAskInCall = WM_APP + 2;  // to the tray window: 1 while an app is using the camera

// Uninstalling runs as an administrator, who may be another person to Windows and cannot reach this one's camera and settings. So the uninstaller
// sends kLeave to whichever of these windows is there, and that program, which runs as this person, takes them away. installer/molecam.iss has the
// same names and number.
constexpr wchar_t kLeavingWindow[] = L"MoleCamLeaving";            // of "MoleCamUpdate uninstall"
constexpr wchar_t kUninstalling[] = L"MoleCam.Uninstalling";       // a mutex, there for as long as the uninstaller runs
constexpr UINT kLeave = WM_APP + 4;

}  // namespace molecam
