# Backlog

Things worth doing in a later version, that nobody has started. What is under way, and what comes next, is in [HANDOVER.md](HANDOVER.md). Security problems never go
here, because this file is public: see [SECURITY.md](../SECURITY.md).

**The next big release is 1.0.0,** perhaps a few weeks after 29 December 2026 (the owner). No date is set. Items 1 to 6 are for it (the owner, 30 December 2026). The Microsoft Store approved 0.8.2 on 31 December, and he confirmed this plan that day, with nothing to be started until he says so.
Item 7 was added to it on 31 December (the owner). Items 8 to 11 were added that day too, for after 1.0.0.
Item 12 was added to it on 1 January 2027 (the owner), and is written, on a branch. Item 13 holds what was found that day and is not decided.

When work starts on one, move it to the handover. When it is out, delete it: the website's **What's new** is the record.

| | What | Added | When |
|---|---|---|---|
| 1 | [Accessibility](#1-accessibility) | 29 December 2026 | **1.0.0** |
| 2 | [Updates that are harder to miss](#2-updates-that-are-harder-to-miss) | 29 December 2026 | **1.0.0** |
| 3 | [A link to the website in Settings](#3-a-link-to-the-website-in-settings) | 29 December 2026 | **1.0.0** |
| 4 | [Five languages](#4-five-languages) | 30 December 2026 | **1.0.0** |
| 5 | [Inno Setup 7](#5-inno-setup-7) | 29 December 2026 | **1.0.0** |
| 6 | [Clapping that is noticed more often](#6-clapping-that-is-noticed-more-often) | 30 December 2026 | **1.0.0** |
| 7 | [Mute and unmute](#7-mute-and-unmute) | 31 December 2026 | **1.0.0** |
| 8 | [A spoken framing guide](#8-a-spoken-framing-guide) | 31 December 2026 | 1.1 |
| 9 | [A mode for signing](#9-a-mode-for-signing) | 31 December 2026 | 1.2 |
| 10 | [Message cards](#10-message-cards) | 31 December 2026 | Not decided |
| 11 | [Quick privacy](#11-quick-privacy) | 31 December 2026 | Not decided |
| 12 | [Updates that are never lost](#12-updates-that-are-never-lost) | 1 January 2027 | **1.0.0**: written, on the branch `sure-updates` |
| 13 | [Knowing who still uses it](#13-knowing-who-still-uses-it) | 1 January 2027 | Not decided |

## 1. Accessibility
**Why:** a blind person may not be told whether others can see them. That matters more in MoleCam than anything else on this list. It would also let us tick the Microsoft
Store's optional box, "tested to meet accessibility guidelines", which stays unticked until all of this is done.

What was found on 29 December 2026 by reading the code of 0.8.2, not by trying it:
- The label at the top of the screen (`app/label.cpp`) has no name that a screen reader can read, and nothing announces a change.
- Its colours are fixed, so it ignores high contrast themes. Its contrast is good otherwise: about 14:1, and 7:1 when vanished.
- Settings uses Windows' own controls, with labels, Tab order and access keys. The tray icon answers to the keyboard. Every gesture's effect except zoom is in the menu too.

Found on 31 December 2026, also by reading the code of 0.8.2:
- **Blur may hide hands.** The outline of the person often misses them, so `motion/motion.cpp` adds the hands being tracked. But it tracks only while gestures are on. Blur is
  on from the start and gestures are off, so as installed nothing protects hands. That matters most to people who sign.
- **Zoom needs two hands.** Pinching with both is the only way to do it: there is no menu entry or shortcut.
- **Shortcuts are fixed,** and each needs four keys at once.
- **How long to hold a gesture, and how exact it must be, are fixed** in `motion/gestures.cpp`.

To do:
- [ ] Have screen readers announce vanishing, freezing, coming back, and any trouble with the webcam, even when MoleCam is not the window in front.
- [ ] Give the label a readable name, and Windows' own colours when a high contrast theme is on.
- [ ] Have Settings announce its status line when that changes.
- [ ] Measure the flashing in Zap and the other ways to go against WCAG 2.3.1 (three flashes a second). Everyone in the call sees them. Not looked at yet.
- [ ] Look at whether the effects should be calmer when Windows' animations are turned off.
- [ ] Track hands whenever blur is on, not only with gestures on, and never act on them while gestures are off. Measure what it costs a slow computer. Fast hands may still be
      lost: see 6.
- [ ] Zoom in and out from the menu and with shortcuts.
- [ ] Let people choose their own shortcuts, a single key included. Say so if another app has it.
- [ ] A setting for how long to hold a gesture. After that, look at letting people record a gesture of their own.
- [ ] Add accessibility checks of the settings window and the menu to the build.
- [ ] By hand, by the owner, on a real laptop: Narrator, Magnifier, the On-Screen Keyboard, a high contrast theme, and 200% scaling.
- [ ] Only then, tick the Store's box, and say so in the README and on the website.

Microsoft's lists: [the Store's declaration](https://learn.microsoft.com/windows/apps/publish/publish-your-app/msi/product-declarations) and
[the checklist](https://learn.microsoft.com/windows/apps/design/accessibility/accessibility-checklist).

## 2. Updates that are harder to miss
**Today,** up to 0.8.2: MoleCam looks once a day, never during a call. For a newer version it shows one Windows notification, "Click here to install it, or find it in
Settings later", and a click asks before installing. **Each version is mentioned once, ever.** Whoever misses it, or has notifications off, only finds out by opening Settings.

**What it should do** (the owner, 30 December 2026):

| | An ordinary update | One that resolves a security issue |
|---|---|---|
| Notices | The first, and two reminders, about 3 and 10 days later | At most one a day, until it is installed |
| Then | It waits in Settings and the tray menu, with a mark on the icon, and says no more | It goes on being offered |
| With "look for updates" turned off | Nothing is said | It is offered all the same: security first |

Nothing installs by itself, and nothing is said during a call. He does not want to annoy people who do not want an update, nor to alarm anyone. For security: "MoleCam 1.0.1 is
available. This update resolves a security issue, so we recommend installing it when you have a minute."

To do:
- [ ] **It must be in 1.0.0.** 0.8.2 cannot learn any of this: it goes on mentioning each version once.
- [ ] **Say which updates are for security in a small signed file of its own,** beside `update.txt`. Never add a line to `update.txt`: 0.8.2 and earlier take exactly five lines, and
      would refuse every update after that. Unsigned, anyone could fake a security notice. `tools/release/sign.ps1` writes it, and [RELEASING.md](RELEASING.md) must say when to change it.
- [ ] **It gives the first version without the issue,** not "this release is for security". Then someone on 1.0.0 is still told when 1.0.1 fixed it and 1.0.2 is the newest.
- [ ] **With "look for updates" off,** fetch only that file, once a day, and say nothing unless it applies to this version.
- [ ] **That changes a promise, so say it plainly and before it happens:** today, off means that nothing is fetched. Change the wording of the setting, the README, the website, the privacy
      policy and its date, and 1.0.0's news. People who turned it off in an earlier version must be told once. Keep a way to have no checks at all, for those who need it, such as a
      firewall rule for `MoleCamUpdate.exe`, and describe it.
- [ ] While an update waits, **Install MoleCam 1.2.3** in the tray menu, and a **blue dot at the bottom right of the icon** (chosen by the owner from four), the same for both kinds of
      update. Nothing red or yellow, and nothing that moves. It stays after the reminders end, and goes once the update is installed. This works with notifications off.
      On the icon's 256 by 256 drawing: a circle of `#4cc2ff`, 44 in radius, centred on 196, 196, with a gap of the icon's own navy around it, 14 wide. Draw each size of
      `app/app.ico` for itself, and look at 16 pixels on a dark and a light taskbar.
- [ ] **The words by the icon** (its tooltip) start with what they say today, because that is the only place by the clock that tells whether you can be seen: the icon looks the same in
      every state. The update comes after it: "MoleCam 1.0.1 is ready to install", and for security, "It resolves a security issue". Windows allows 127 characters.
- [ ] Count a notice only when it is shown. One found just as a call starts must come after it: today it is marked as mentioned.
- [ ] A notification with buttons, **Install**, **Later** and **What's new**, if it can be done without much added. Look at what it adds to the program first:
      `tests/no_network.py` must still hold, and virus scanners judge every new thing. No "skip this version": the reminders end by themselves.
- [ ] Tests, in `tests/update.ps1`: both kinds of update, each reminder, the setting off, a forged or missing security file, and a security fix that is not in the newest version.
- [ ] It must work with a keyboard and a screen reader: see 1. The notices are in all five languages: see 4.
- [ ] Copies from the Microsoft Store use this same updater. Microsoft says that [the Store does not update EXE apps](https://learn.microsoft.com/windows/apps/publish/publish-your-app/msi/publish-update-to-your-app-on-store)
      that people already have, so nobody is offered an update twice. The owner would like updates to come from the Store. That needs an MSIX package, which cannot carry the
      camera today: see "The Microsoft Store" in [HANDOVER.md](HANDOVER.md). Look again before 1.0.0 whether either has changed.
- [ ] Each new version is sent to the Store by hand (step 9 of [RELEASING.md](RELEASING.md#each-release)). Microsoft has a tool that a release could use instead.

## 3. A link to the website in Settings
**molecam.fyi**, near the version number, with **What's new** beside it. There is none in the app today.

- [ ] `MoleCam.exe` is not allowed to open web addresses: `tests/no_network.py` stops the build, and that is part of the privacy promise. So ask `MoleCamUpdate.exe` to open it, and
      let it open only addresses that are written into it. Do not loosen the test for `MoleCam.exe`.
- [ ] It opens the person's own browser, and only when they click. Check that the README and the privacy policy still say what is true.

## 4. Five languages
**1.0.0 comes out in English, French, Spanish, German and Brazilian Portuguese** (the owner, 30 December 2026): the app, setup, and the Store listing. **Why:** the Store
listing is in English, French and Spanish from 0.8.2, but the app is only in English, and the listings say so.

What was found on 30 December 2026 by reading the code of 0.8.2:
- The words are in several places: `app/settings.rc`, the menu, messages and notifications in `app/`, the updater in `update/`, and `installer/molecam.iss`.
- The words that others in the call may see, such as CAMERA IS IN USE, are drawn into the picture by `common/image.cpp`, with small letters of its own. They need accents too.

To do:
- [ ] Put every text in one place for each language. Follow Windows' language, with English for any other, and a choice in Settings.
- [ ] Decide the language of the words in the picture, since others in the call see them too.
- [ ] Translate the app, the updater and setup. Inno Setup has its own texts in all five.
- [ ] Make room in Settings: German is often longer. Take a picture of the settings window and the menu in each language in the build, and look at them.
- [ ] A test that fails if a language lacks a text, or if a text does not fit.
- [ ] Keep the access keys different within each window and menu, and check that screen readers use the right language: see 1.
- [ ] The names of the ways to go (Zap, Burrow and so on): translate them or keep them? The Store listings keep them in English today.
- [ ] Have a native speaker read each translation, the French and Spanish Store listings included. Claude wrote those two, and nobody has checked them.
- [ ] Store listings in German and Brazilian Portuguese. In all of them, take out "MoleCam is in English", and take new screenshots. In Partner Center, add the languages to both packages.
- [ ] Decide whether the website, the support page and the privacy policy are translated too, and in which languages questions are answered.
- [ ] From then on every release needs its **What's new** in five languages for the Store: add that to [RELEASING.md](RELEASING.md#each-release).

## 5. Inno Setup 7
Setup is made with version 6, which is on GitHub's Windows machines. Version 7 is out. It was left alone on 29 December: a new installer engine gives virus
scanners something new to judge just as 0.8.2 is to calm them down. Fetch it at a fixed version, with its SHA-256.

## 6. Clapping that is noticed more often
**Why:** tried on film of real people for the first time on 30 December 2026, applause was mostly missed. The clips were 240p, from the HMDB51 research set, made larger
to 720p. In 19 of them one person claps three times or more, roughly facing the camera: it was noticed in 2. It never went off in 216 clips of people talking, waving,
eating, drinking and so on. The clips are old and blurred, so a webcam should do better, but how much better is not known.

What was found: the counting is not the main trouble. In all but one clip, both hands were seen in about a third of the pictures or fewer, and in three no hand at all, because one hand hides
the other and quick hands blur. Kinder counting rules, chosen on these same clips, reached 5 of 19 with no false alarms.

To do:
- [ ] Try it on a real webcam first, at 720p or better: Settings, **Show what it sees**, near and far, quick and slow.
- [ ] If it is missed there too, look at how `HandFinder` (`motion/vision.cpp`) loses the second hand as they meet, before changing `ClapCounter`.
- [ ] Count a clap from one hand that swings to and from where the two last met. Waving must still not count.
- [ ] Keep the clips out of the repository: they are not ours to share.

## 7. Mute and unmute
**Why:** people who vanish can still be heard, and MoleCam can only tell them to mute themselves. The owner calls it a big gap (31 December 2026).

**The rule** (the owner, 31 December 2026, in place of a longer plan from earlier that day): **on video, you are not muted. Off video, you are.**

| | Microphone |
|---|---|
| A call starts | Unmuted, unless the last one ended while you were vanished: see below |
| You vanish, or pause the video | Muted |
| You come back | Unmuted |
| The call ends | Unmuted |
| The setting is off | MoleCam never changes it |

One setting: **Mute me when I'm off video**, on from the start. There is no mute of its own in the menu, and no shortcut for it. Frozen counts as on video, because others still see
a picture: a choice made here, which the owner can change.

**It must never listen:** no sound is opened, read or recorded, and there is no virtual microphone. Windows has a mute switch for each microphone, apart from its sound:
[`IAudioEndpointVolume::SetMute`](https://learn.microsoft.com/windows/win32/api/endpointvolume/nf-endpointvolume-iaudioendpointvolume-setmute). A call app's own mute is separate, so
somebody who muted themselves in Teams should stay muted there. Nothing has been tried yet.

**If a call ends while you are vanished and muted, the next one starts that way** (the owner, 31 December 2026). Between the two, the microphone is on. As the next one starts, a
note on the screen says so, with **a single key, Space, that brings you back and unmutes you**. The note and the key go after five seconds. Then the usual "Hidden and muted" label stays,
and Ctrl+Alt+Shift+V or the menu brings you back, as today.

### With Teams
**Agreed by the owner, 31 December 2026.** There are two switches, and people hear you only when both are on: Teams' own, which MoleCam never touches, and Windows', which MoleCam turns off only
while you are vanished or paused in MoleCam. So: to be gone, vanish. To talk unseen, turn the camera off in Teams.

| You | What happens |
|---|---|
| Vanish while your Teams microphone is on | Silent. Teams may still show you as unmuted, so our label has to say it |
| Mute in Teams, vanish and come back | Still muted in Teams. Our label says that MoleCam has unmuted you, never that people can hear you |
| Turn the camera off in Teams while on video | MoleCam changes nothing. You can talk |
| Turn the camera off in Teams **while vanished** | Stay muted. By the plain rule this looks like the end of the call, and would unmute somebody who is hiding |
| Turn it on again in the same call | As you were: vanished and muted, or on video |
| Join with the camera off | MoleCam does not see the call, and changes nothing. If you were vanished before, turning the camera on later hides and mutes you, with the note |
| Wait on the page before joining | Teams shows a preview there, so the five seconds may run out before you join. Show the note each time the camera starts |
| Vanish, then present | Nobody hears you. Turn the camera off in Teams instead, or turn the setting off |

- [ ] **Know when a call has really ended:** when the camera **and** the microphone are let go, not the camera alone. Windows lists which programs are using a microphone, and whether
      they are active, without any sound being opened:
      [`IAudioSessionManager2`](https://learn.microsoft.com/windows/win32/api/audiopolicy/nn-audiopolicy-iaudiosessionmanager2). Other programs, such as Voice access, may hold a
      microphone all day, and must not count.
- [ ] Try each row in Teams. We do not know whether it lets go of the microphone when muted, restarts the camera on joining, warns about a microphone that Windows has muted, or
      changes its own button with a headset.
- [ ] Then try the same in Zoom and Meet.

Also decided by the owner that day:
- **The single key is Space.** It works whatever window is in front, so somebody typing as a call starts could appear by accident, and for those five seconds Space does not reach
  the window they are typing in.
- **People who work by voice turn the setting off.** Muting every microphone also silences Voice access and dictation, so they could not ask to come back. Say so beside the setting.

To do:
- [ ] **Try it first,** on a real laptop, in Teams, Zoom and Meet: does it silence the call, does the app's own mute stay as it was, does Windows show the microphone as in use, and
      does it ask for permission?
- [ ] **While muted, something on the screen always says so** (the owner): "Hidden and muted", on the label at the top of the screen and in the words by the icon. Screen readers
      announce it too: see 1. Today the label goes away when the video is paused (`app/main.cpp`): while muted, it must stay. It also says "your mic is not affected", which must change.
- [ ] **Guard Space against accidents:** take it only while the note is up, ignore a key that is already held down, and look at waiting for a short pause in typing first. Windows can
      say when a key was last pressed, but not which. Try it while typing in Teams' chat, and on the page before joining.
- [ ] **Mute every microphone, not only Windows' default one,** including one plugged in while muted. Then nobody has to choose, and a call that uses another one is silent too.
- [ ] The label goes by the real switch. It must never say "muted" when people can hear, whether muting failed or something else unmuted them.
- [ ] **Never leave it muted by accident:** unmute when MoleCam closes, updates or is uninstalled, and when it starts again after a crash.
- [ ] Unmuting also undoes a mute that somebody set in Windows, or perhaps with a key on the laptop. Say so beside the setting.
- [ ] **The promise changes, so change the words in the same release:** the README, the website, the support page and the privacy policy say, or may imply, that MoleCam never
      touches the microphone. Proposed: "MoleCam never listens to your microphone. It only switches it off while you are off video, and you can turn that off."
- [ ] A check in the build that fails if the app contains anything that can record sound, like `tests/no_network.py` for the network.

## 8. A spoken framing guide
**Why:** a blind or partially sighted person cannot easily check how they look on camera. Other tools help before a call. We found none that keeps watch during one, but did not look
at everything.

- [ ] Say what to change: "move left", "too dark", "your face is out of the picture". Before a call when asked, and during one only when something goes wrong.
- [ ] Work out the wording, and how often it may speak, so that it does not talk over the call or a screen reader. Check that a call does not pick it up through the speakers.
- [ ] `FaceFinder` already finds a face, but runs only when a hand is seen. Measure what it costs to run it more often.
- [ ] Off until turned on. All of it stays on the computer, like the rest.
- [ ] Have blind and partially sighted people try it before we say that it helps.

## 9. A mode for signing
**Why:** hands that leave the picture, or are blurred away, take the words with them. This would work in any call app.

- [ ] One switch that protects hands from blur (see 1), keeps the face and both hands in the picture, and turns gestures off, so that signing does not set off confetti.
- [ ] Say when hands leave the picture, on the label and not by sound alone.
- [ ] It does not translate signing, and must never seem to.
- [ ] Have Deaf people who sign try it before we say that it helps.

## 10. Message cards
**Why:** for people who do not speak, or have lost their voice for a while. Type or pick a short message, such as "I'm typing a reply", and it shows on the picture.

- [ ] Look first at what else does this.
- [ ] It must be readable when the picture is small, and in all five languages: see 4. `common/image.cpp` has only small letters of its own today.
- [ ] A screen reader in the call cannot read words in a picture. Say so, and suggest the call's own chat as well.

## 11. Quick privacy
**Why:** tics, seizures, tiredness or personal care can make somebody need to be out of sight at once.

- [ ] One key, which the person chooses (see 1), to vanish at once, as Ctrl+Alt+Shift+V does today, then a card such as "Back in a moment".
- [ ] Say plainly, on the label too, whether people can still hear you: see 7.

## 12. Updates that are never lost
**Why:** "a lost upgrade is a lost install" (the owner, 1 January 2027). Found that day by reading the code of 0.8.2, not from a report:
- **The updater said that all was well once Setup had *started*.** Setup closes MoleCam first. If it then failed, or antivirus ended it, MoleCam stayed closed and nothing said so.
- **With another person's administrator password,** the update went in, but MoleCam stayed closed, and only the README said that it would.

Done on the branch `sure-updates`, for 1.0.0:
- [x] The updater waits for Setup, then opens MoleCam again as the person who uses it, whether it worked or not and whoever the administrator was.
- [x] If it did not finish, MoleCam says so, in a notification and in Settings, and offers to try again.
- [x] Updating **from 0.8.2 or earlier,** whose updater cannot be changed: Setup opens MoleCam again if it fails, and says so if it has to be opened by hand. If Setup itself is ended
      from outside, nothing can be done there.
- [x] **MoleCam starts with Windows from the first install, and looks for updates, unless the person turns either off** (the owner, 1 January 2027). Up to 0.8.2 it does not start until somebody
      ticks that in Settings, so after a restart MoleCam is closed: no camera, and no look for updates. Setup has a box, ticked. From the Microsoft Store it is on without a box, and MoleCam says so
      the first time it opens. Looking for updates was already on. An update still installs only when the person says so.
- [x] Tests: a file in use, Setup ended from outside, an older updater, and another person.

Still to do:
- [ ] Merge it when work on 1.0.0 starts. Its messages are in all five languages: see 4. Its wording must fit the reminders: see 2.
- [ ] By hand, by the owner, on a real laptop: one update with another account's administrator password. The tests cannot type one.
- [ ] **People who update from 0.8.2 keep what they have,** which for most is off, because an update never changes a setting. Not decided whether to turn it on for them.
- [ ] Say in the Store's listing that MoleCam starts with Windows, when 1.0.0 is submitted.
- [ ] By hand: look at the page in Setup with the box, and restart once with it ticked.
- [ ] Virus scanners look again at `MoleCamUpdate.exe`, because it now renames itself and waits. Microsoft flagged it once before: see [HANDOVER.md](HANDOVER.md).
- [ ] Say it in 1.0.0's news. The website says nothing about it until then.

## 13. Knowing who still uses it
Found on 1 January 2027. None of it is decided.

- [ ] **The count of update checks is mostly our own builds.** Each full build looks at the real `update.txt` about six times (`tests/update.ps1`, `tests/webcam.ps1`, `tests/memory.ps1`), and
      GitHub counts each look. From 27 to 31 December about 290 of 300 were ours. Have the tests look somewhere that is not counted. Until then a day with a build tells nothing.
- [ ] Test that it looks again after 24 hours. The code was run on its own across the New Year and through three years of minutes, and was right, but no build tests it.
- [ ] The first check in `tests/update.ps1` also passes if GitHub does not answer.

## Decided against
- **Counting updates apart from downloads** (the owner, 30 December 2026): a copy that updates itself counts as a download, as it does today. Nothing to change.
