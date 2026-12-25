# WinCam Motion

A camera for Windows 11 on ARM that sits between your webcam and your video calls. You pick **WinCam Motion** as your camera, and
it passes your real webcam through. Gesture effects come next.

**Status: version 0.1, pass-through only.** There are no gestures yet.

- No kernel driver, no certificate, nothing else to install
- Your webcam is only on while an app is watching
- Everything stays on your computer. Nothing is recorded or sent anywhere, and it never touches audio
- If the app stops, callers see a plain card, never a surprise picture

## Install
You need Windows 11 on ARM and administrator rights.

1. Open the newest green run under **Actions > Build** and download **WinCamMotion-arm64**.
2. Extract the zip.
3. In PowerShell **as administrator**, in the extracted folder:

       Get-ChildItem | Unblock-File
       .\install.ps1

4. In your call, choose the camera **WinCam Motion (Windows Virtual Camera)**. Restart the call app if it was already open.

Run `install.ps1` again from a newer download to update. Close anything that is using a camera first, because it restarts
Windows' camera services.

To remove it, in PowerShell as administrator:

    & "$env:ProgramFiles\WinCam Motion\uninstall.ps1"

## Use
Click the tray icon, a ring with an orange centre:

| | |
|---|---|
| Top line | What is happening now |
| Pause video | Turns the webcam off and shows callers a VIDEO PAUSED card |
| Webcam | Which real camera to use. Automatic takes the first one that is not virtual |
| Start with Windows | Off unless you turn it on |
| Exit | The camera stays in your list and shows a card until you start the app again |

## If something goes wrong
| You see | Do this |
|---|---|
| WINCAM MOTION IS NOT RUNNING | Start **WinCam Motion** from the Start menu |
| CAMERA IS IN USE | Close the other app that is using your real webcam |
| CAMERA ACCESS IS BLOCKED | Turn on camera access, and access for desktop apps, in Settings > Privacy & security > Camera |
| The wrong camera | Pick another under **Webcam** in the tray menu |
| "Windows would not add the camera" | Run `install.ps1` as administrator again |
| Not in your call app's list | Restart the app |

The log is `%LOCALAPPDATA%\WinCamMotion\log.txt`. It holds events and errors, never pictures. To see what Windows gets from the camera:

    & "$env:ProgramFiles\WinCam Motion\wcm-probe.exe"

## How it works

    webcam -> WinCamMotion.exe (tray app, runs as you) -> pipe -> WinCamMotionSource.dll (in Windows' camera service) -> Teams, Meet, Zoom

- `app/` reads the webcam and writes each picture to a named pipe that only you and Windows' own services can open.
- `source/` is the camera itself. Windows loads it into its camera service. It offers 1080p, 720p, 480p and 360p at 30 pictures
  a second, resizes to suit, and draws the cards.
- `common/` is the picture format and conversion, with no Windows in it.
- The DLL connects only while something is watching, which is how the app knows when to turn the webcam on.

Effects will go in `app/engine.cpp`, between reading a picture and sending it.

## Build and test
On Windows 11 on ARM with Visual Studio 2022 or later and its C++ ARM64 tools:

    cmake -S . -B build -A ARM64
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

Every push does this on GitHub, then installs the package on a real Windows 11 ARM machine and checks the camera through Windows
and in Microsoft Edge (`tests/end_to_end.ps1`). Those machines have no webcam, so they use `WinCamMotion.exe --test-pattern`.

**Not covered by tests:** a real webcam, the tray menu, and the Teams and Zoom apps.

See [NOTICE.md](NOTICE.md) for acknowledgements.
