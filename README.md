# MoleCam

**[molecam.fyi](https://molecam.fyi)** shows what it does, and has the download.

<a href="https://apps.microsoft.com/store/detail/XP8B9WP0XMLQW8"><picture><source media="(prefers-color-scheme: dark)" srcset="site/public/img/microsoft-store-light.svg"><img src="site/public/img/microsoft-store-dark.svg" height="52" alt="Download MoleCam from the Microsoft Store"></picture></a>

A camera for Windows 11 that sits between your webcam and your video calls. It blurs your room and answers to your hands.
You pick **MoleCam** as your camera in Teams, Meet or Zoom.

| Do this | And this happens |
|---|---|
| **Two fingers to your temple or forehead**, other fingers folded, held 0.5 s | You vanish [in the way you choose](#how-you-vanish), leaving black, [the mole](docs/gone-underground.jpg), an empty room or a picture of your own. Do it again to come back |
| **Pinch with both hands and stretch** | Zoom in, up to 3×. Push together to zoom out |
| **Thumbs up**, held 0.7 s | Confetti |
| **Heart with both hands**, held 0.5 s | Hearts |
| **Clap three times** (from 0.7.0) | Clapping hands fly up, and more with every clap. It watches for this, and does not listen |

- **Gestures are off until you turn them on** in [Settings](#use). Each can be turned off by itself.
- **Background blur is on from the start.** Turn off the blur in Teams, or it will blur the effects too.
- **Your microphone is never touched.** When you cut to black, people can still hear you.
- **Your pictures stay on your computer.** Nothing is recorded or sent. The app has no network code. Every build is searched for any, and watched
  for connections while it runs.
  A separate program looks for [updates](#updates) once a day, which you can turn off.
- **The AI engine is Microsoft's, and can report to Microsoft.** MoleCam turns that off. [What we found, and what may be left](#the-ai-engine-and-microsoft).
- Your webcam is only on while an app is watching.

## Where the idea came from
MoleCam was inspired by **[Slipring](https://github.com/AhsanAyaz/slipring)** by [Ahsan Ayaz](https://github.com/AhsanAyaz), which he shared on Reddit: touch two fingers to your
forehead and vanish from the call. It runs on Linux with an NVIDIA card, so MoleCam was written separately for Windows. Slipring is
under the GPL 3.0 or later, and none of its code is used here. If you are on Linux, try the original.

## Install
You need Windows 11 and administrator rights. From version 0.6.0, the same setup program is for ARM processors, such as Snapdragon, and for
Intel and AMD. The Intel and AMD version is new, and has not been tried on a real laptop yet, so please say how it goes.

1. Download **MoleCam-setup.exe** from the [newest release](https://github.com/molehome/MoleCam/releases/latest), or get MoleCam from the
   [Microsoft Store](https://apps.microsoft.com/store/detail/XP8B9WP0XMLQW8), which installs the same program, and go to step 4.
2. **Check it, if you like.** [molecam.fyi](https://molecam.fyi/#install) shows the SHA-256 of the real file, after checking molehome's signature on it. To see your copy's, type this in PowerShell, in the folder it is in:

       Get-FileHash .\MoleCam-setup.exe

   That only reads the file. If the two differ, delete it. Do not rely on the SHA-256 on the release's page alone: whoever could swap the file could
   change that too. You can also [check where it was built](#check-where-it-was-built).
3. Close your calls, then double-click **MoleCam-setup.exe**.
   - **Windows may warn you.** Versions up to 0.7.0 are not signed for Windows, so Windows cannot say who made them. From 0.8.1, MoleCam is
     [signed](CODE_SIGNING.md), and the publisher should be **Open Source Developer Oliver Bell**. If Windows shows another one for those, or none, do
     not run it. MoleCam is new, so Windows is still learning to trust it, and may warn you about a signed version too. A warning does not mean it found a virus, and
     it does not mean the file is safe. If you are happy with what you have read here, choose **More info**, then **Run anyway**. If Windows or
     your antivirus names a threat, stop and [tell us](https://github.com/molehome/MoleCam/issues). If you are not sure, do not install it. On a
     work computer, ask your IT team first.
   - **It asks for administrator rights** because it copies files to Program Files, adds a camera to Windows, and restarts Windows'
     camera services. It does not change your firewall, but [you can](#block-it-in-your-firewall). [Uninstalling](#remove) undoes all of it.
   - **MoleCam starts when you sign in to Windows,** so that its camera is ready and it can look for updates. Untick the box in setup if you would rather it did not, or turn it off later in Settings.
     Copies from the Microsoft Store do the same, without showing the box. An update never changes what you chose.
4. In your call, choose the camera **MoleCam (Windows Virtual Camera)**. Restart the call app if it was already open.
   Using your webcam's microphone? Keep it selected in your call app. MoleCam only replaces the picture.

MoleCam then [offers newer versions itself](#updates). You can also run a newer setup over the top. Your settings stay.

## Check where it was built
This is optional. From version 0.6.1, GitHub keeps a signed public record of the commit and workflow that built each setup program. To check a
download against it, with the [GitHub command line](https://cli.github.com) installed and signed in:

    gh attestation verify .\MoleCam-setup.exe --repo molehome/MoleCam --signer-workflow molehome/MoleCam/.github/workflows/build.yml --source-ref refs/tags/v0.8.2 --deny-self-hosted-runners

Put the version you downloaded in place of `0.8.2`. It shows that GitHub's own machines built that exact file from that tag of this repository.
It does not show that the code is safe: for that, read it. Version 0.6.0 and earlier have no such record.

## The AI engine and Microsoft
MoleCam finds your hands and your outline with [ONNX Runtime](https://github.com/microsoft/onnxruntime), a free, open-source engine by Microsoft. It
runs on your computer. It also has telemetry: it can report to Microsoft about itself and the computer it is on.

- **What Microsoft says.** [Its privacy notice](https://github.com/microsoft/onnxruntime/blob/v1.32.0/docs/Privacy.md) says that the official builds,
  those for Windows included, send these reports over the internet, and that this is on unless it is turned off.
- **What we found** in version 1.32.0, on 29 December 2026:
  - **For Windows,** which is what MoleCam comes with, we found no code in the file that sends anything over the internet. It can tell Windows' own event
    tracing about itself, and Windows may pass that to Microsoft, depending on your diagnostic settings.
  - **For Linux,** the code is there. We left it on, to see. It saved a device number and a report, with the kind of processor, the memory, the system and the name of
    the program, and contacted a Microsoft address within four minutes. There was no picture in that report.
- **What MoleCam does.** It uses both of the switches that Microsoft gives for this, as the engine starts. With them, the same test on Linux saved
  nothing and contacted nothing.
- **What may be left.** Microsoft says that the engine may already have noted its own start before the second switch can work. On Windows that would be one event
  for Windows' event tracing.
- **What we do next time.** We keep the engine up to date, so this could change. [The tests](#build-and-test) look for its reports in every build, and stop
  the build if they find any. If we ever cannot turn it off, we will say so here.

If you would like more than our word, [block MoleCam in your firewall](#block-it-in-your-firewall). That stops the app's own connections, but not what Windows sends.

## Block it in your firewall
This is optional. MoleCam's camera app has no network code, and [every build is checked for it](#how-it-works). If you would rather not take our word
for that, have Windows' firewall block it too. Versions up to 0.7.0 did this for you. Newer ones leave your firewall alone, so it is your choice.

To add the rule, run this in PowerShell as administrator, after installing:

    New-NetFirewallRule -DisplayName 'MoleCam: no network' -Direction Outbound -Action Block -Program "$env:ProgramFiles\MoleCam\MoleCam.exe"

- **MoleCam works the same with it,** and still gets [updates](#updates). `MoleCamUpdate.exe` fetches those, and the rule does not cover it. To stop
  that too, turn off the daily look in Settings.
- **It covers `MoleCam.exe` only,** the app that sees your webcam. It does not cover Windows' own camera service, which passes the picture to your call.
- **Updated from 0.7.0 or earlier?** You already have this rule: updating leaves it there. To check, run `Get-NetFirewallRule -DisplayName 'MoleCam: no network'`.
- **It needs Windows' firewall to be on.** If another firewall has taken over, add the rule there instead.
- **Uninstalling MoleCam does not remove it.** Left behind, it does no harm. To take it away, as administrator:

      Remove-NetFirewallRule -DisplayName 'MoleCam: no network'

## Remove
Close your calls, then **Settings > Apps > Installed apps > MoleCam > Uninstall**. That removes the app, the camera, the Start menu
entry, your settings and the log. Your real webcam is not affected. A [firewall rule](#block-it-in-your-firewall), if you have one, stays. From
version 0.8.2 it does this even if you type another person's administrator password.

**Does somebody else use MoleCam on the same computer?** Windows keeps the camera and settings for each person, and uninstalling cannot reach theirs.
So before you uninstall, each of them should close MoleCam and run this in PowerShell as themselves:

    Start-Process "$env:ProgramFiles\MoleCam\MoleCam.exe" --forget -Wait

## Use
Click the tray icon, a ring with an orange centre, for its menu. To practise, open the Windows **Camera**
app and switch to MoleCam.

| Menu | |
|---|---|
| Vanish, Freeze, Confetti, Hearts, Applause | The same without a gesture |
| Back to normal | Undoes black, freeze and zoom |
| Blur background | On or off for now. When MoleCam next starts, it goes by the setting |
| Pause video | Turns the webcam off and shows a card |
| Settings | Everything below |
| Close MoleCam | The camera stays in your list and shows a card until you start the app again |

**Settings** opens in the middle of the screen. Changes take effect at once. Move it anywhere, such as a second screen, and leave it open
if you like: closing it leaves MoleCam running. It is an ordinary window, so people can see it if you share the screen it is on.

| Settings | |
|---|---|
| Blur background when MoleCam starts | On or off. A change here counts at once too. The menu changes it only until MoleCam closes |
| Webcam | Which real camera to use |
| Gestures | Turn them on, and choose which |
| When I vanish | [How you go, and what others see](#how-you-vanish) while you are gone |
| Shortcuts | What they are, and whether another app has taken one |
| MoleCam | Start with Windows, and look for updates now or once a day. Both are on from the start. **Install** appears here when there is a newer version |

| Shortcut | |
|---|---|
| Ctrl+Alt+Shift+V | Vanish, or come back. Always at once and to black, whatever you have chosen. A gesture cannot undo it: only this or the menu brings you back |
| Ctrl+Alt+Shift+F | Freeze, or carry on |
| Ctrl+Alt+Shift+N | Back to normal |

The picture is black for a moment at the start of a call, while your webcam wakes up.

A label at the top of your screen says when others cannot see you, or see a still picture. It is left out of screen sharing.

If you are black or frozen when a call closes, the next one opens in black, until you come back or close MoleCam. A frozen picture
is never carried into another call, and it stays frozen if your webcam changes.

## How you vanish
In Settings, under **When I vanish**, there are two lists. Any choice in one goes with any in the other.

| How I go | |
|---|---|
| Zap | You ripple, tear into strips and turn electric blue, then thin to a beam that closes |
| Fizzle | You sparkle, swell a little and pop |
| Burrow | Earth heaps up and you dig yourself down into it |
| Plughole | You swirl round and down a hole |
| Timber | You turn into a cardboard cut-out, wobble and fall over |
| Surprise me | One of those, and never the same one twice running |
| No animation | You are gone at once |

| Others see | |
|---|---|
| Black | |
| The mole | [Gone underground, back shortly](docs/gone-underground.jpg) |
| An empty room | Your room without you: [see below](#leaving-an-empty-room) |
| My picture | A PNG or JPEG that you pick with **Choose picture** |

- Your picture fills the screen, so the edges of a square or tall one are cut off. See-through parts become black.
- MoleCam keeps its own copy of it, `%LOCALAPPDATA%\MoleCam\picture.nv12`, so you can move or delete the original. Uninstalling removes the copy.
- Until an animation ends, after one to two seconds, people can still see parts of you. When it matters, use Ctrl+Alt+Shift+V.

## Leaving an empty room
In Settings, under **When I vanish**, set **Others see** to **An empty room**.

- **There is nothing to set up.** MoleCam learns the room during each call, which takes 5 to 10 seconds. It says when it is ready.
  If you vanish sooner, others see black.
- **Part of the room is made up.** What it has seen beside you is real. What is always behind you is painted by an AI model on your
  computer, so it is a likely wall or shelf, not yours. Background blur hides the difference well.
- **It follows the light**, and starts again if the laptop moves.
- **If it is unsure, it goes to black**, for example if the laptop moves while you are gone. It can still make mistakes: a quick
  movement near your edges might show. When it matters, use Ctrl+Alt+Shift+V.
- **The webcam stays in use** while you are gone, since the rest of the room is live. Others see and hear whatever else is there.
- The learned room is kept in memory only, and forgotten when the call ends.

## Updates
Once a day MoleCam looks here for a newer version. If there is one it tells you once, and adds **Install** to Settings. Nothing is
installed until you say so and Windows has asked for permission, and never while an app is using your camera.

- `MoleCamUpdate.exe` does this. The app that sees your camera still cannot use the network. See the [privacy policy](https://molecam.fyi/privacy).
- Every update must carry molehome's signature. Anything else is deleted, and so is an older version.
- Setup closes MoleCam for about a minute, and then it opens again by itself, even if somebody else's administrator password was typed.
- **If the update does not finish,** MoleCam opens again and says so, and you can try again from Settings. Updating *from* 0.8.2 or earlier, it opens again
  but cannot always say why.

## If something goes wrong
| You see | Do this |
|---|---|
| MOLECAM IS NOT RUNNING | Start **MoleCam** from the Start menu. A copy run from any other folder is not accepted |
| BLUR IS NOT AVAILABLE | A file is missing, and it will not show your room by accident. Install again, or turn blur off |
| CAMERA IS IN USE | Close the other app that is using your real webcam |
| CAMERA ACCESS IS BLOCKED | Turn on camera access, and access for desktop apps, in Settings > Privacy & security > Camera |
| An update that was not installed | If MoleCam says that antivirus may have removed it, please leave it at that and [let us know](https://github.com/molehome/MoleCam/issues). Nothing was changed |
| The update did not finish | Try again from Settings. If it happens twice, install the newest version over the top. Your settings stay |
| The wrong camera | Pick another under **Webcam** in MoleCam's settings |
| Blur you cannot turn off, or gestures that rarely work | Turn off background blur in your webcam's own settings, such as Logitech's app for a Brio. It blurs your hands before MoleCam sees them |
| A gesture is not noticed | Keep the whole hand in the picture, hold it still, and add light. **Show what it sees**, in Settings, gives the live measurements against what is needed. The menu and shortcuts do not need your hands to be seen |
| Clapping is not noticed | Clap at least three times, a little apart each time, with both hands in the picture. It needs good light: quick hands blur, and MoleCam loses them. On a slow computer it may miss quick claps |
| A shortcut does nothing | Another app has taken those keys. MoleCam warns you when it starts and as each call begins, and Settings shows which. Close that app and it works again within seconds, or use the menu. Vanishing with the shortcut works even if the effects could not start |

The log is `%LOCALAPPDATA%\MoleCam\log.txt`. It holds events, timings and your webcam's name, never pictures.
With **Show what it sees** on, it also holds measurements of your hands.

## How it works

    webcam -> MoleCam.exe (tray app: blur, hands, effects) -> pipe -> MoleCamSource.dll (in Windows' camera service) -> your call

| Folder | |
|---|---|
| `app/` | The tray app: webcam, menu, settings window, label, and the pipe, which only you and Windows' own services can open |
| `motion/` | What happens to a picture. No Windows in it, so it also builds and runs on Linux |
| `source/` | The camera itself, which Windows loads into its camera service |
| `common/` | The picture format, resizing and the cards |
| `models/` | Google's hand, face and person models, and LaMa, which paints rooms. `tools/room/` converts it |
| `pictures/` | The mole and its molehill. `tools/pictures/` renders them |
| `update/` | The updater, the only part that uses the network |
| `installer/` | The setup program |
| `site/` | The website, [molecam.fyi](https://molecam.fyi). No part of the app. See [its README](site/README.md) |

- `motion/vision.cpp` finds hands, the face and your outline. `motion/gestures.cpp` decides what is a gesture, and holds every
  hold time and distance. `motion/motion.cpp` draws the effects.
- Hands are followed on a second thread, so a slow picture there never holds up the video.
- The camera takes pictures only from the `MoleCam.exe` installed beside it, so another program cannot pose as the app.
- `installer/molecam.iss` is the setup program and the uninstaller, made with Inno Setup. It asks the app to close, and ends it by force only if that fails.
- `motion/room.cpp` learns the room and fills in what is behind you. The painting takes seconds, so it has a thread of its own.
- While others see black, the mole or your own picture, the live picture is not used at all. With an empty room it is, everywhere but where you are. An animation takes one to two seconds, so until it ends people can still see parts of you. If an effect fails, callers see a card, never the plain picture.
- The models run on the processor with ONNX Runtime 1.32.0, which we keep up to date. [It can report to Microsoft, and MoleCam turns that
  off](#the-ai-engine-and-microsoft).
- **Choose picture** opens in a second MoleCam process, which never has the camera (`app/picture.cpp`). Windows' file window can show places on a
  network, and a picture file could be made to do harm, so both are kept away from the process that sees you. It gets only plain pixels.
- **Nothing but the updater can go online,** and the code keeps that promise by itself. `tests/no_network.py` lists the parts of Windows that the
  shipped programs may use, and fails the build at anything else, or if a file they need is missing. `tests/webcam.ps1` has Windows record every connection while the app is put to
  work, and fails if the app made or tried one.

## Build and test
On Windows with Visual Studio 2022 or later and its C++ tools. For Intel and AMD, use `-A x64`:

    cmake -S . -B build -A ARM64
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

`motion/` and its tests also build on Linux with the same commands, without `-A`.

Every push that changes more than `site/` does this on GitHub for both kinds of processor, makes one setup program for both, and then:
- `tests/end_to_end.ps1` runs the setup program, looks at the camera through Windows and Microsoft Edge, then uninstalls it and checks
  that nothing is left
- `tests/another_person.ps1` uses MoleCam as somebody who is not an administrator, has one uninstall it, and checks that nothing is left for either
- `tests/update.ps1` tries forged, damaged, swapped, missing and older updates, makes Setup fail and ends it half way, then installs a real one
- `tests/webcam.ps1` puts it through a rough day with fake webcams: unplugged, frozen, busy and refusing to start; pause, blur,
  black, freeze and a thumbs up; two apps at once; the camera service restarting; 40 quick openings; and a long watch for leaks. It also looks for reports that
  [the AI engine](#the-ai-engine-and-microsoft) may have saved to send later

Two more jobs repeat the tests on slower builds that watch for mistakes with memory, such as reading past the end of a picture. They are never
shipped, and a release does not wait for them. One is for `motion/`, on Linux, and also looks for undefined behaviour,
and checks that the AI engine stays quiet (`tests/engine_quiet.sh`). The other is for the
camera, the app (`tests/memory.ps1`) and the updater, on Windows for Intel and AMD, because Microsoft's checker is not for ARM. To do it yourself, add
`-DMOLECAM_CHECK_MEMORY=ON` to the first command above.

**Not covered by tests:** a real webcam, an ordinary Intel or AMD laptop (those tests run on Windows Server 2025), the Teams and Zoom apps, and how each gesture feels with a real person. Clapping has
been tried only on moving pictures made from a photograph of a hand, not on a film of someone clapping.

## Reporting a problem
Open an issue, with the log if you can, or see [molecam.fyi/support](https://molecam.fyi/support) for other ways to get help. For anything to do with security or privacy, see [SECURITY.md](SECURITY.md) instead.

Want to help? See [CONTRIBUTING.md](CONTRIBUTING.md), which also says [how people are credited](CONTRIBUTING.md#credit).

## Code signing policy
MoleCam is signed for Windows from version 0.8.1. [CODE_SIGNING.md](CODE_SIGNING.md) says what is signed, who approves it, and what the app does with your data.

## Licence
Copyright 2026 molehome. MoleCam's own code is under the [Apache License 2.0](LICENSE). It comes with no warranty.
See [NOTICE.md](NOTICE.md) for the other work it uses, and the licences of that work.
