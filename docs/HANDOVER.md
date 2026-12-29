# Handover, 29 December 2026

Where MoleCam stands and what comes next. **Start with "Next".** Delete a line once it is done, and this file once it is empty.

## Where things are
| | |
|---|---|
| Newest version | **0.7.0** (27 December), withdrawn to a pre-release the same day: see 0 below, for ARM, Intel and AMD: it adds clapping. Its files, signature and build record were checked. Signed for updates with molehome's key, but not signed for Windows |
| Website | [molecam.fyi](https://molecam.fyi), live, from `site/`. **Its download has been paused since 28 December**: see 0 below |
| Tried on a real laptop | 0.5.0 or earlier, in Teams: vanishing (black, mole, empty room) and zoom work well, thumbs up less so before 0.4.1 |
| Not known to be tried on a real laptop yet | Clapping, anything on Intel or AMD, the black start-up picture, and the settings window on a second screen |

## Next

### 0.8.2, on the branch `uninstall-cleanly`: not on `main`
**0.8.1 is out as a signed pre-release** (29 December; its signing worked first time). VirusTotal found nothing in its setup program, Microsoft included. Still
to come, all by the owner: Defender on the Latitude, the new privacy policy, making it the latest, and the update test. See the plan for 0.8.1 below.

0.8.2 is for the **Microsoft Store**, which checks that uninstalling leaves nothing. In 0.8.1, if one person uses MoleCam and another's administrator password
removes it, the first keeps a dead camera in their list, and their settings. Found on 29 December with the signed file (branch `store-exe`, a test only).
- **Settings > Apps now runs `MoleCamUpdate.exe uninstall`** instead of Inno Setup's own program. It runs as the person who is there, asks for the
  administrator, and takes away what is theirs when the uninstaller says so (`kLeave` in `update/update.h`). It is in the updater because the app
  may not start other programs. If MoleCam is running, it does the same for itself.
- **A third person's camera is still out of reach.** The README tells them to run `MoleCam.exe --forget`. That option replaces `--unregister`.
- `tests/another_person.ps1` tries it. It cannot type a password into Windows' question, so nobody has tried that part: do it once by hand.
- The date of its news on the website must be the day it comes out. The website must not change until the owner says so: see below.
- **The Store takes our setup program as an EXE.** What to enter, and the text, are in the owner's private document "MoleCam: Microsoft Store submission".
  Submit 0.8.2 or later, not 0.8.1.

### The plan for 0.8.1, decided on 29 December
**The certificate came on 29 December, and 0.8.1 is on `main`, not released.** Next: the owner tags it and approves the signing.

**The website must not change until 0.8.1 is known to pass the virus scanners** (the owner, 29 December). What is new in `index.html` is marked
`data-from="0.8.1"` and stays hidden until then. `privacy.html` has no such marks, so its new version waits on the branch **`privacy-0.8.1`**. **Merge that once the
signed files have passed, and before 0.8.1 is made the latest:** 0.8.1 does things that only the new version describes. Set its date then.

Nobody tries 0.8.0 on a laptop. The owner waits for the certificate, signs everything, and releases 0.8.1, all from the branch `leaner-setup`:
1. Done: the certificate.
2. **0.8.1 is prepared.** If it comes out on another day than 29 December, change the date of its news on the website. Merged to `main` on 29 December.
3. **He tags it and approves the signing.** It comes out as a pre-release, which nobody is offered.
4. **Check the signed file:** VirusTotal, its build record, and Defender on the Latitude, without installing it.
5. **He makes it the latest, and at once updates the Latitude with Look now.** That is the test of the updater, and the first time the new animations
   (Burrow, Plughole, Timber) and the new ONNX Runtime meet a real webcam. Compare "Effects took" in the log with what it was.
6. **If it is bad,** make it a pre-release again, and fix it in 0.8.2.

Steps 3 to 6 are in `docs/RELEASING.md`, "Each release". What he has not decided: when the website's download comes back (see 0 below).

### The branch `vanish-styles`: 0.8.0, not on `main` and not to be released
It was made to be tried unsigned. On 29 December the owner chose not to, and to go straight to a signed **0.8.1**: see the plan above. Do not tag 0.8.0.
0.6.1 stays the one on offer until then. The branch itself is now part of `leaner-setup`.

Two lists in Settings replace the three buttons and the zap box: how you go (Zap, Fizzle, Burrow, Plughole, Timber, Surprise me, none) and what others
see (black, the mole, an empty room, a picture of your own). It has everything in 0.7.1, whose news is now part of 0.8.1's.
- **Not tried:** any of the three new animations on a real webcam or a real person, or on the ARM laptop. Compare "Effects took" in the log there. On two
  Linux cores at 1080p they take a little less time than the zap. Plughole stretches the face, which may be too much on a real one.
- **Choosing a picture** happens in a second process without the camera, because Windows' file window can reach a network: see `app/picture.h`. That added
  `comdlg32` and `windowscodecs` to `tests/no_network.py`, one function of each.
- **Blur is in the menu too,** until MoleCam closes. The setting is what it starts with.
- **The shortcut now always means black.** Up to 0.7 it showed the mole if that was chosen, which was not what the README said.
- Old settings (`Zap`, `Mole`, `Room`) are read once and left alone, so going back to an older version works.
- **Still to do before a release:** the television on the website shows only the zap and the fizzle; the project register.

### The branch `leaner-setup`: the next one to go on with
Made on 29 December from `vanish-styles` with `windows-signing` merged in, so it replaces both. It is 0.8.1 since the certificate came.
The release is made from it: see the plan above. The aim of the rest is to give virus scanners less to dislike:
- **Setup** no longer runs `netsh`. It leaves the old firewall rule alone. The README says how to add that rule by hand, for anyone who wants it, and how to take it away. It asks the app to close (`WM_CLOSE`) and waits up to
  8 seconds before `taskkill`. `net stop` for the camera services is still there.
- **Not installed any more:** `molecam-probe.exe`, which only the tests use and now bring themselves, and the parts of the Visual C++ runtime that nothing loads.
- **The updater** has an answer of its own (6) for a download that was taken away. It used to say "Not genuine".
- **The build** notes a fingerprint of each package and of ssign, and what signs them compares it: see `docs/RELEASING.md`.
- **ONNX Runtime is 1.32.0,** no longer 1.26.0, and what it can report is on the README, the website and in the privacy policy: see 1b.
- **GitHub's actions and `puppeteer-core`** are at their newest: see "Keeping things up to date" in `docs/RELEASING.md`.
- **Each signed program can be had by itself,** for VirusTotal and Microsoft (`tools/release/for_scanning.ps1`), at the bottom of the release's run.
- **A release now stays a pre-release** until the owner makes it the latest by hand. Before, approving the signing offered it to everyone at once. The
  change is in the `release` job, which only a real release runs, so 0.8.1 is the first to try it. When it has run, look that the release still says
  **Pre-release**, and that `releases/latest` still leads to the version before.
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
- The owner reports what is flagged to Microsoft at microsoft.com/wdsi/filesubmission. The form takes up to 500 MB.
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
1. Done, 29 December: Certum issued it, and he added `CERTUM_EMAIL` and `CERTUM_OTP` to the `release` environment himself. Never ask for the secret.
   Nothing has tried it against Certum yet.
2. Done: `tools/release/certificate.psd1`, and step 3 too. The three files there say that 0.8.1 is the first signed version, so change all if it is not.
3. Change what these say about Windows' warning, and name the publisher: `CODE_SIGNING.md`, `README.md` (two places), and
   `site/public/index.html`. On the website, mark it with `data-from` the first signed version. The release notes in `build.yml` are done. A new
   certificate does not stop the warning at once.
4. Go on with the plan for 0.8.1 above. The signing is now part of `leaner-setup`, which is the branch to merge. The first real release is also the first time that ssign talks to Certum for us, so expect to look closely.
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

### 1b. ONNX Runtime: current, kept quiet, and said out loud
The owner decided on 29 December: keep everything up to date, keep the privacy promise, and say plainly and without malice that Microsoft's engine can report
back. If it could not be turned off, that would be fine too, as long as we say so. So it is 1.32.0. Other versions were looked into that day (not
1.27.0 or 1.31.0):

| | Windows files | Linux file | Its own privacy notice |
|---|---|---|---|
| 1.26.0, 1.27.1, 1.28.0 | Windows' event tracing only | Nothing | Event tracing, on Windows only |
| 1.29.0, 1.30.0 | The same | Reports to `mobile.events.data.microsoft.com` (1DS) | 1DS on Linux and others, on by default |
| 1.31.1, 1.32.0 | The same, as far as could be found | The same | 1DS in official Windows builds too, on by default |

What was tried with 1.32.0 on Linux:
- **Left on,** it saved `deviceid` and `onnxruntime.db` in `~/.cache/Microsoft/DeveloperTools/.onnxruntime` at once, sent nothing in the first 8 seconds, and had looked up
  that address and connected within 4 minutes. The owner guessed that it reports seldom, and he was right.
- **`DisableTelemetryEvents` alone** did not stop it saving. **`ORT_DISABLE_TELEMETRY=1`** did. `Environment()` in `motion/vision.cpp` uses both, and MoleCam's
  code saved nothing and connected to nothing.
- **With `CI` or `GITHUB_ACTIONS` set it keeps quiet by itself.** So our tests on GitHub could not have noticed it. They now hide those names, and look for what it
  saves, not only for connections.
- **Not known:** whether the switch would work on Windows, because the Windows file has nothing to switch. If a later one does, `tests/no_network.py` should stop the build.
- **Event tracing** has been in every version on Windows, 1.26.0 included. `DisableTelemetryEvents` turns it off, but only after the engine has started, so an event about the
  start may come first. Only a build of our own, with `--no_telemetry`, would be rid of that: a long build, and a DLL that is ours to sign, not Microsoft's.
- **On GitHub's Windows machines** (run 52508431991) 1.32.0 tried no connection, saved no report, and was as fast as 1.26.0. "Effects took" on ARM was 27.7 ms,
  then 21.0 ms on a second go, where 21 is usual. On Intel it was 11.7 ms.
- **If antivirus objects to 0.8.1,** build once with 1.26.0 to see whether the engine is the reason.
- The privacy policy has no `data-from`: its new part goes live when `leaner-setup` is merged. It is true of the older versions too. Set its date then.

### 1c. Inno Setup 7
Setup is made with version 6, which is on GitHub's Windows machines. Version 7 is out. It was left alone on 29 December: a new installer engine gives virus
scanners something new to judge just as 0.8.1 is to calm them down. Do it after 0.8.1, fetched at a fixed version with its SHA-256.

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
- **A signed release is a pre-release first** (29 December). The owner checks the signed file, and then makes it the latest by hand.
- **No firewall rule** (27 December, from 0.7.1). Setup should not change people's firewalls. The code has to keep the promise by itself, so
  `tests/no_network.py` is a list of what is allowed, not of what is forbidden. Add to that list only after looking at why.
- Apache 2.0. No code from Slipring, and it is credited in the README and on the website.
- **No open-palm freeze gesture.** It went off when he touched his face. Freeze stays in the menu and on its shortcut.
- The shortcut Ctrl+Alt+Shift+V always means black, at once, whatever is chosen.
- Vanishing goes to black whenever MoleCam is unsure of the room. Part of an empty room is made up by a model (LaMa), and we say so.
- No drawing of the BBC test card or other people's characters: the mole is our own render (`tools/pictures/`).
- **Everything is kept up to date** (29 December), ONNX Runtime included. What it can report to Microsoft is turned off, tested and said publicly, as plain fact: see 1b.
- A new ONNX Runtime goes in only once it is known what it reports, and that is written down.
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
