# Backlog

Things worth doing in a later version, that nobody has started. What is under way, and what comes next, is in [HANDOVER.md](HANDOVER.md). Security problems never go
here, because this file is public: see [SECURITY.md](../SECURITY.md).

**The next big release is 1.0.0,** perhaps a few weeks after 29 December 2026 (the owner). No date is set. Items 1 to 3 are for it.

When work starts on one, move it to the handover. When it is out, delete it: the website's **What's new** is the record.

| | What | Added | When |
|---|---|---|---|
| 1 | [Accessibility](#1-accessibility) | 29 December 2026 | **1.0.0** |
| 2 | [Updates that are harder to miss](#2-updates-that-are-harder-to-miss) | 29 December 2026 | **1.0.0** |
| 3 | [A link to the website in Settings](#3-a-link-to-the-website-in-settings) | 29 December 2026 | **1.0.0** |
| 4 | [Inno Setup 7](#4-inno-setup-7) | 29 December 2026 | After 0.8.2. Not decided whether it is in 1.0.0 |

## 1. Accessibility
**Why:** a blind person may not be told whether others can see them. That matters more in MoleCam than anything else on this list. It would also let us tick the Microsoft
Store's optional box, "tested to meet accessibility guidelines", which stays unticked until all of this is done.

What was found on 29 December 2026 by reading the code of 0.8.2, not by trying it:
- The label at the top of the screen (`app/label.cpp`) has no name that a screen reader can read, and nothing announces a change.
- Its colours are fixed, so it ignores high contrast themes. Its contrast is good otherwise: about 14:1, and 7:1 when vanished.
- Settings uses Windows' own controls, with labels, Tab order and access keys. The tray icon answers to the keyboard. Every gesture's effect is in the menu too.

To do:
- [ ] Have screen readers announce vanishing, freezing, coming back, and any trouble with the webcam, even when MoleCam is not the window in front.
- [ ] Give the label a readable name, and Windows' own colours when a high contrast theme is on.
- [ ] Have Settings announce its status line when that changes.
- [ ] Measure the flashing in Zap and the other ways to go against WCAG 2.3.1 (three flashes a second). Everyone in the call sees them. Not looked at yet.
- [ ] Look at whether the effects should be calmer when Windows' animations are turned off.
- [ ] Add accessibility checks of the settings window and the menu to the build.
- [ ] By hand, by the owner, on a real laptop: Narrator, Magnifier, the On-Screen Keyboard, a high contrast theme, and 200% scaling.
- [ ] Only then, tick the Store's box, and say so in the README and on the website.

Microsoft's lists: [the Store's declaration](https://learn.microsoft.com/windows/apps/publish/publish-your-app/msi/product-declarations) and
[the checklist](https://learn.microsoft.com/windows/apps/design/accessibility/accessibility-checklist).

## 2. Updates that are harder to miss
**Today,** up to 0.8.2: MoleCam looks once a day, never during a call. For a newer version it shows one Windows notification, "Click here to install it, or find it in
Settings later", and a click asks before installing. **Each version is mentioned once, ever.** Whoever misses it, or has notifications off, only finds out by opening Settings.

To do:
- [ ] A notification with buttons: **Install**, **Later** and **What's new**. Buttons need a newer kind of notification than the one MoleCam uses. Look at what that adds to
      the program first: `tests/no_network.py` must still hold, and virus scanners judge every new thing. If it is too much, a small window of our own by the clock.
- [ ] **Later** reminds after some days, not every day. Ignoring it counts as Later. Offer to skip a version too.
- [ ] While an update waits, **Install MoleCam 1.2.3** at the top of the tray menu, and a mark on the icon. This works with notifications off.
- [ ] Never during a call, as now. One found just as a call starts must be shown after it: today it is marked as mentioned without being shown.
- [ ] It must work with a keyboard and a screen reader: see 1.
- [ ] Copies from the Microsoft Store use this same updater. Microsoft says that [the Store does not update EXE apps](https://learn.microsoft.com/windows/apps/publish/publish-your-app/msi/publish-update-to-your-app-on-store)
      that people already have, so nobody is offered an update twice. The owner would like updates to come from the Store. That needs an MSIX package, which cannot carry the
      camera today: see "The Microsoft Store" in [HANDOVER.md](HANDOVER.md). Look again before 1.0.0 whether either has changed.
- [ ] Each new version is sent to the Store by hand (step 9 of [RELEASING.md](RELEASING.md#each-release)). Microsoft has a tool that a release could use instead.

## 3. A link to the website in Settings
**molecam.fyi**, near the version number, with **What's new** beside it. There is none in the app today.

- [ ] `MoleCam.exe` is not allowed to open web addresses: `tests/no_network.py` stops the build, and that is part of the privacy promise. So ask `MoleCamUpdate.exe` to open it, and
      let it open only addresses that are written into it. Do not loosen the test for `MoleCam.exe`.
- [ ] It opens the person's own browser, and only when they click. Check that the README and the privacy policy still say what is true.

## 4. Inno Setup 7
Setup is made with version 6, which is on GitHub's Windows machines. Version 7 is out. It was left alone on 29 December: a new installer engine gives virus
scanners something new to judge just as 0.8.2 is to calm them down. Fetch it at a fixed version, with its SHA-256.
