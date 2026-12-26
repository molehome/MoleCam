# Handover, 26 December 2026

Where MoleCam stands and what comes next. **Start with "Next".** Delete a line once it is done, and this file once it is empty.

## Where things are
| | |
|---|---|
| Public release | **0.5.1** (26 December), the first one. Signed for updates with molehome's key, but not signed for Windows |
| On `main` | **0.5.2**, built and tested, **not released** |
| Website | [molecam.fyi](https://molecam.fyi), live, from `site/`. It checks a release's signature before offering it |
| Tried on a real laptop | 0.5.0 or earlier, in Teams: vanishing (black, mole, empty room) and zoom work well, thumbs up less so before 0.4.1 |
| Not tried on a real laptop yet | Updating itself, and the black start-up picture in 0.5.2 |

## Next

### 1. SignPath application
SignPath signs open-source Windows programs for free. The form is at [signpath.org/apply](https://signpath.org/apply), and its rules at
[signpath.org/terms](https://signpath.org/terms). **The owner submits it himself:** it has a CAPTCHA, and terms to agree to.

**Before it goes in**
- [ ] The website must say **"Code signing policy"** in those words, on the home page and by the download. Today it only links to
      `CODE_SIGNING.md` from "isn't signed for Windows yet". Do not say that SignPath signs MoleCam: it has not accepted it.
- [ ] Decide whether to apply now or wait. SignPath asks for evidence that people use and trust the project, and has turned down new
      projects for lack of it. On 26 December there were 6 downloads, some of them our own checks, and no reviews or discussion.
      Claude's advice was to wait until there is something to link to. The owner decides.

**Answers**

| Field | Answer |
|---|---|
| Project name | MoleCam |
| Repository URL | https://github.com/molehome/MoleCam |
| Homepage URL | https://molecam.fyi |
| Download URL | https://molecam.fyi/#install |
| Privacy policy URL | https://molecam.fyi/#private |
| Wikipedia URL | Leave blank |
| Tagline | A free virtual camera that blurs your room and lets you vanish from a video call with a gesture. |
| Category | The closest to video or communication |
| Maintainer type | Individual |
| Build system | GitHub Actions |
| Name and email | The owner's own |
| Company | Leave blank: a personal project |
| How you found them | The closest to an AI assistant (Claude) |

> **Description.** MoleCam is a free, open-source virtual camera for Windows 11 on ARM. It sits between a webcam and video-calling apps
> such as Teams, Meet and Zoom, blurs the room, and answers to hand gestures: vanishing from the picture, zooming, and showing confetti or
> hearts. Video is processed entirely on the user's own computer and is never recorded or sent. MoleCam is licensed under Apache 2.0, and
> is built and tested in public on GitHub Actions.

> **Reputation.** Discussion: [link]. Independent review or article: [link]. Downloads: [number] since 26 December 2026.

**If it is accepted:** the release job has to sign our `.exe` and `.dll` files *before* Setup is made, then Setup itself, and only then run
`sign.ps1`, because signing changes the file that `update.txt` describes. Then update `CODE_SIGNING.md`, the README and the website.

### 2. Release 0.5.2
What it changes for people: calls open in black instead of the STARTING picture, each file says what it is in its Properties, and Setup
mentions the daily look for updates. It is also **the first real test of MoleCam updating itself.**

- [ ] The owner installs 0.5.1 first, if he has not. Anything older cannot update itself.
- [ ] Check that the newest **Build** run on `main` is green.
- [ ] The owner opens
      [this link](https://github.com/molehome/MoleCam/releases/new?tag=v0.5.2&target=main&title=MoleCam%200.5.2&prerelease=1), checks that
      **Set as a pre-release** is ticked, publishes, and approves the run about 15 minutes later. [RELEASING.md](RELEASING.md) has the rest.
- [ ] Check what was published: five files, a good signature, and molecam.fyi offering 0.5.2 with no warning. `site.txt` and `site.sig`
      are made for the first time in this release, so look closely.
- [ ] The owner chooses **Updates > Look now** and installs it that way. Then a real call, to see the black start.

### 3. Security review
An independent review on 26 December found 13 things. The website's two (its file check, and its request logs) and the wrong wording are
fixed. The rest are open, and their details are **in the owner's private report, not here**. Ask him for it. Several belong in the
next app release after 0.5.2, and are worth doing **before MoleCam is promoted** anywhere, while few people have it.

### 4. Then
- Tell people about it, for example on Reddit, with credit to Slipring and a short clip. That is also what SignPath wants to see.
- The repository's **About** text still mentions freeze as a gesture, and has no link to the website. Only the owner can change it.

## Decisions already made
- Apache 2.0. No code from Slipring, and it is credited in the README and on the website.
- **No open-palm freeze gesture.** It went off when he touched his face. Freeze stays in the menu and on its shortcut.
- The shortcut Ctrl+Alt+Shift+V always means black, at once, even from an empty room.
- Vanishing goes to black whenever MoleCam is unsure of the room. Part of an empty room is made up by a model (LaMa), and we say so.
- No drawing of the BBC test card or other people's characters: the mole is our own render (`tools/pictures/`).
- ONNX Runtime stays at 1.26.0, which has no networking in it. Look at later releases for security fixes now and then.
- Windows adds "(Windows Virtual Camera)" to the camera's name. There is no supported way to change that.
- The app has no network code. Only `MoleCamUpdate.exe` goes online.

## Good to know
- **From a Claude session,** pushing tags, changing repository settings and seeing the `release` environment are all refused, so the owner
  does those. `gh api` may accept only the repository's old name, `molehome/video-wincam-motion`.
- **The `release` environment** must list a reviewer, have administrator bypass off, and allow the *tag* pattern `v*`. A branch rule with
  the same pattern looks alike and blocks every release.
- **Claude apps may refuse to download an `.exe`.** Zip it first.
- **A webcam's own blur** (Logitech's app for a Brio, for example) hides hands from MoleCam. It is the first thing to check when gestures fail.
- **Gestures were tuned** on public photographs of real hands: thumbs up is noticed in 36 of 38, a heart in 76 of 114, mostly missed when
  the hands are small. Praying hands once passed for a heart, and there is a test for that.
- `motion/` builds and tests on Linux in a minute or two, so try changes there before the 13-minute Windows run.
