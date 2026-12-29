# Handover, 28 December 2026

Where MoleCam stands and what comes next. **Start with "Next".** Delete a line once it is done, and this file once it is empty.

## Where things are
| | |
|---|---|
| Newest version | **0.7.0** (27 December), withdrawn to a pre-release the same day: see 0 below, for ARM, Intel and AMD: it adds clapping. Its files, signature and build record were checked. Signed for updates with molehome's key, but not signed for Windows |
| Website | [molecam.fyi](https://molecam.fyi), live, from `site/`. **Its download has been paused since 28 December**: see 0 below |
| Tried on a real laptop | 0.5.0 or earlier, in Teams: vanishing (black, mole, empty room) and zoom work well, thumbs up less so before 0.4.1 |
| Not known to be tried on a real laptop yet | Clapping, anything on Intel or AMD, the black start-up picture, and the settings window on a second screen |

## Next

### The branch `vanish-styles`: 0.8.0, not on `main` and not to be released
**The owner decided on 28 December** that 0.8.0 is only for him to try, and to show to virus scanners, unsigned. The release will be **0.8.1**, signed with
the certificate: change the version, and the version and date of its news on the website. Do not tag 0.8.0: a release is offered to everyone. 0.6.1 stays
the one on offer until then.

Two lists in Settings replace the three buttons and the zap box: how you go (Zap, Fizzle, Burrow, Plughole, Timber, Surprise me, none) and what others
see (black, the mole, an empty room, a picture of your own). It has everything in 0.7.1, whose news is now part of 0.8.0's.
- **Not tried:** any of the three new animations on a real webcam or a real person, or on the ARM laptop. Compare "Effects took" in the log there. On two
  Linux cores at 1080p they take a little less time than the zap. Plughole stretches the face, which may be too much on a real one.
- **Choosing a picture** happens in a second process without the camera, because Windows' file window can reach a network: see `app/picture.h`. That added
  `comdlg32` and `windowscodecs` to `tests/no_network.py`, one function of each.
- **Blur is in the menu too,** until MoleCam closes. The setting is what it starts with.
- **The shortcut now always means black.** Up to 0.7 it showed the mole if that was chosen, which was not what the README said.
- Old settings (`Zap`, `Mole`, `Room`) are read once and left alone, so going back to an older version works.
- **Still to do before a release:** the television on the website shows only the zap and the fizzle; the newer ONNX Runtime (1b); signing (1);
  the project register.

### The branch `leaner-setup`: the next one to go on with
Made on 29 December from `vanish-styles` with `windows-signing` merged in, so it replaces both. It is still 0.8.0, and still not for `main` until there
is a certificate. To make the release from it: 0.8.1, as above, and "Once he has it" under 1. The aim of the rest is to give virus scanners less to dislike:
- **Setup** no longer runs `netsh`. It leaves the old firewall rule alone. The README says how to add that rule by hand, for anyone who wants it, and how to take it away. It asks the app to close (`WM_CLOSE`) and waits up to
  8 seconds before `taskkill`. `net stop` for the camera services is still there.
- **Not installed any more:** `molecam-probe.exe`, which only the tests use and now bring themselves, and the parts of the Visual C++ runtime that nothing loads.
- **The updater** has an answer of its own (6) for a download that was taken away. It used to say "Not genuine".
- **The build** notes a fingerprint of each package and of ssign, and what signs them compares it: see `docs/RELEASING.md`.
- **Not known:** whether this changes what any scanner says. Check the setup program on VirusTotal and on a real PC.

### 0. 0.7.0 is on hold
On 27 December, Microsoft Defender blocked the 0.7.0 setup program as `Program:Win32/Wacapew.C!ml`: in the browser, and probably in MoleCam's own updater,
which said "Not genuine, so refused". Its signature and build record are right. So 0.7.0 is a pre-release, which nobody is offered, and **0.6.1 is the
newest release again**. Defender found nothing in 0.6.1 on the owner's PC that day. On VirusTotal, late on 28 December, nothing flagged 0.7.0 any more, Microsoft included,
though six scanners timed out. DeepInstinct still flagged 0.6.1. Not yet tried again on a real PC.
- **The website offers no download, since 28 December.** The owner chose to pause it, say openly that a couple of scanners flag MoleCam, and point people
  to this repository. Both 0.7.0, still a pre-release, and 0.6.1 can be had there on the same basis. MoleCam's own updater still offers 0.6.1.
  Keep the wording calm and exact: 0.6.1 is the last one that *Defender* did not flag, not the last that nothing flagged.
- **To bring the website's download back,** when he says so: set `HELD` to `false` in `site/src/index.js`. Then put back the README's first line, its
  note under Install, and its steps 1 and 2, which said that molecam.fyi shows the SHA-256 after checking the signature.
- The owner reports it to Microsoft at microsoft.com/wdsi/filesubmission. The form takes 50 MB, and Setup is 64 MB, so send the program files in a ZIP
  with the password `infected`.
- **To bring 0.7.0 back:** check the file on VirusTotal and download it on a real PC, then make it the latest release. The website's note about it goes by
  itself (`data-until`). Set `RELEASED` in `site/src/index.js`, and take the notes out of the README.
- **0.7.1 is on `main`, not released.** It has no firewall rule, so its setup program is a new file, which Microsoft has not seen. Check it on VirusTotal
  and on a real PC before it is offered to anybody.

### 1. A certificate for Windows
SignPath did not accept MoleCam. The owner has ordered a certificate instead, and on 27 December was waiting to be verified. It must allow signing from GitHub's machines, so not one
on a USB key or card.

It is Certum's Open Source certificate in the cloud. On 28 December Certum asked him to repeat the identity check. **The signing is written, on
the branch `windows-signing`**, and `docs/RELEASING.md` there describes it. Keep it off `main` until there is a certificate: with it, a release
without one stops.

**Once he has it:**
1. He saves the login secret and adds it to the `release` environment himself. Never ask for it.
2. Fill in `tools/release/certificate.psd1`: the serial number, and the exact name.
3. Change what these say about Windows' warning, and name the publisher: `CODE_SIGNING.md`, `README.md` (two places), and
   `site/public/index.html`. On the website, mark it with `data-from` the first signed version. The release notes in `build.yml` are done. A new
   certificate does not stop the warning at once.
4. Merge the branch, and release. The first real release is also the first time that ssign talks to Certum for us, so expect to look closely.
   If it fails, nothing is published.

**The Microsoft Store needs the certificate too.** The owner has reserved the name MoleCam there. Tried on 27 December, on GitHub's Windows 11 ARM and
Windows Server 2025 Intel machines (branch `store-test`, last commit `95abb14`, runs 52119893385 and 52120380794), with 0.7.1 inside a Store package (MSIX):
- With only the package, Windows would not add the camera. A package registers its camera file for one user, and Windows' camera service runs as Local
  Service, which gets "class not registered".
- With the usual registration for the whole computer added by hand, the same package worked on Intel: live picture, card when closed, no administrator
  rights for the app. On ARM the camera showed its card, but the app was stopped by Windows' own question about the camera, which nobody was there to answer.
- A package may ask for that registration (`desktop7:Scope="machine"`), but only with `Microsoft.classicAppCompatElevated_8wekyb3d8bbwe`, which
  Microsoft has to grant and says goes to few apps. Not tried.

So the way in is the Store's other kind of listing, for an EXE: our setup program, with it and every program file signed, silent, and at an address with
the version in it that never changes. Setup already installs silently, and release addresses on GitHub have the version in them.

### 1b. A newer ONNX Runtime, in the next build
The owner decided on 28 December to include it. Tried that day in a scratch copy, nothing committed:
- **1.32.0** passes the image, gesture and motion tests on Linux. `tests/no_network.py` finds no way to the network in the official ARM file, and the Intel
  file loads no network library either. 1.31.1's files look the same.
- **Be careful with that.** The notes for 1.31.0 say that builds now report usage (1DS) unless made with `--no_telemetry`. The Windows files on NuGet do not
  seem to, but that can change in any release. If a file fails the check, stay where we are or build our own with `--no_telemetry`. Never loosen the check.
- **To do:** take the newest version then, change `ORT_VERSION` and `ORT_HASH` in `CMakeLists.txt` and the comment above them, and `README.md`,
  `CODE_SIGNING.md` and `NOTICE.md`. Run the whole Windows build, which watches for connections while the app runs (`tests/webcam.ps1`), and compare "Effects
  took" in the log on the ARM laptop. The file is 4 to 6 MB bigger.
- **It makes a new setup program,** so check that on VirusTotal and a real PC before it is offered, as for 0.7.1. If antivirus objects, build once with
  1.26.0 to see whether the engine is the reason.

### 2. Try 0.6.0 or later
- [ ] Clapping (0.7.0), on the ARM laptop, near and far, quick and slow. **Show what it sees** gives the distance between the palms and the count
      of claps. The numbers it is judged by are at the top of `motion/gestures.cpp`. Try rubbing hands and talking with them too: neither should count.
- [ ] On an Intel or AMD laptop with Windows 11: install it, a real Teams call, each gesture, vanishing, and uninstall. How fast it is there is
      in the log, as "Effects took".
- [ ] On the ARM laptop: the menu, the settings window on a second screen with another scale, and a call opening in black.
- [ ] Once Intel has been tried, say so in `README.md` and on the website, which both say it is new.

Updating itself has worked on a real laptop, from 0.5.1 to 0.5.2.

### 3. Security review
Claude reviewed the code, the release steps and the website on 26 December. What it found on the website is fixed. The rest is **in the
owner's private report, not here**: ask him for it before planning a release.

### 4. Then
- Tell people about it, for example on Reddit, with credit to Slipring and a short clip.
- The repository's **About** text still mentions freeze as a gesture, and has no link to the website. Only the owner can change it.

## Decisions already made
- **No firewall rule** (27 December, from 0.7.1). Setup should not change people's firewalls. The code has to keep the promise by itself, so
  `tests/no_network.py` is a list of what is allowed, not of what is forbidden. Add to that list only after looking at why.
- Apache 2.0. No code from Slipring, and it is credited in the README and on the website.
- **No open-palm freeze gesture.** It went off when he touched his face. Freeze stays in the menu and on its shortcut.
- The shortcut Ctrl+Alt+Shift+V always means black, at once, whatever is chosen.
- Vanishing goes to black whenever MoleCam is unsure of the room. Part of an empty room is made up by a model (LaMa), and we say so.
- No drawing of the BBC test card or other people's characters: the mole is our own render (`tools/pictures/`).
- ONNX Runtime has been held at 1.26.0 because it has no networking in it. It moves up in the next build, only if the new one has none either: see 1b.
- What decides the version is that promise, so check every new one the same way. Later releases do harden the code, mostly against harmful model files; MoleCam opens only its own.
- Windows adds "(Windows Virtual Camera)" to the camera's name. There is no supported way to change that.
- The app has no network code. Only `MoleCamUpdate.exe` goes online.

## Good to know
- **A release can fail on timing alone.** 0.6.0's did: black took 3.1 seconds on GitHub's ARM machine, where 3 is allowed and 1.2 is usual.
  Running the failed job again was enough. If it happens on a real laptop, look into it.
- **From a Claude session,** pushing tags, changing repository settings and seeing the `release` environment are all refused, so the owner
  does those. `gh api` may accept only the repository's old name, `molehome/video-wincam-motion`.
- **The `release` environment** must list a reviewer, have administrator bypass off, and allow the *tag* pattern `v*`. A branch rule with
  the same pattern looks alike and blocks every release.
- **Claude apps may refuse to download an `.exe`.** Zip it first.
- **A webcam's own blur** (Logitech's app for a Brio, for example) hides hands from MoleCam. It is the first thing to check when gestures fail.
- **Gestures were tuned** on public photographs of real hands: thumbs up is noticed in 36 of 38, a heart in 76 of 114, mostly missed when
  the hands are small. Praying hands once passed for a heart, and there is a test for that.
- **Two jobs look for mistakes with memory** (`memory-linux` and `memory-windows` in `build.yml`). Both found nothing on their first full
  run, on 27 December. A release does not wait for them, so look at them before making a tag. If one ever finds something that could matter
  for security, its report is in GitHub's public log: delete that run's logs, and treat it as private.
- **Clapping was tuned** on moving pictures made from one photograph (`Clap` in `tests/picture.h`). At 30 pictures a second it was noticed in 15 of 16
  ways of clapping. At 15 and below, wide or quick claps are mostly missed, because the hand model loses the hands.
- `motion/` builds and tests on Linux in a minute or two, so try changes there before the Windows run, which takes about 35 minutes.
