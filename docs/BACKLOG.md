# Backlog

Things worth doing in a later version, that nobody has started. What is under way, and what comes next, is in [HANDOVER.md](HANDOVER.md). Security problems never go
here, because this file is public: see [SECURITY.md](../SECURITY.md).

**The next big release is 1.0.0,** perhaps a few weeks after 29 December 2026 (the owner). No date is set. Accessibility is in it.

When work starts on one, move it to the handover. When it is out, delete it: the website's **What's new** is the record.

| | What | Added | When |
|---|---|---|---|
| 1 | [Accessibility](#1-accessibility) | 29 December 2026 | **1.0.0** |
| 2 | [Inno Setup 7](#2-inno-setup-7) | 29 December 2026 | After 0.8.2. Not decided whether it is in 1.0.0 |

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

## 2. Inno Setup 7
Setup is made with version 6, which is on GitHub's Windows machines. Version 7 is out. It was left alone on 29 December: a new installer engine gives virus
scanners something new to judge just as 0.8.2 is to calm them down. Fetch it at a fixed version, with its SHA-256.
