# Backlog

Things worth doing in a later version, that nobody has started. What is under way, and what comes next, is in [HANDOVER.md](HANDOVER.md). Security problems never go
here, because this file is public: see [SECURITY.md](../SECURITY.md).

**The next big release is 1.0.0,** perhaps a few weeks after 29 December 2026 (the owner). No date is set. Items 1 to 6 are for it (the owner, 30 December 2026). Nothing is released before the Microsoft Store has approved 0.8.2, and he then decides how to go on.

When work starts on one, move it to the handover. When it is out, delete it: the website's **What's new** is the record.

| | What | Added | When |
|---|---|---|---|
| 1 | [Accessibility](#1-accessibility) | 29 December 2026 | **1.0.0** |
| 2 | [Updates that are harder to miss](#2-updates-that-are-harder-to-miss) | 29 December 2026 | **1.0.0** |
| 3 | [A link to the website in Settings](#3-a-link-to-the-website-in-settings) | 29 December 2026 | **1.0.0** |
| 4 | [Five languages](#4-five-languages) | 30 December 2026 | **1.0.0** |
| 5 | [Inno Setup 7](#5-inno-setup-7) | 29 December 2026 | **1.0.0** |
| 6 | [Clapping that is noticed more often](#6-clapping-that-is-noticed-more-often) | 30 December 2026 | **1.0.0** |
| 7 | [Store downloads counted apart](#7-store-downloads-counted-apart) | 30 December 2026 | **As soon as MoleCam is in the Microsoft Store** |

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

## 7. Store downloads counted apart
**Start when the owner says that MoleCam is in the Microsoft Store.** He agreed to this on 30 December 2026. It changes only the website and his dashboards, not the app.

**Why:** the Store's two addresses pass the file on from GitHub, so GitHub counts those downloads with all the others. Microsoft's checker fetched both about every ten minutes all day
on 30 December, and each round added one: about 50 of that day's 71. The website's own button has been counted apart since that evening (`site/src/count.mjs`).
Until this is done, the dashboards take the checker away by an estimate from Cloudflare's request counts.

To do, in this order:
- [ ] Check that the listing is live and that 0.8.2's submission has finished. If another version is being checked at the time, wait for it.
- [ ] Look at who fetches the two addresses by then, from Cloudflare's request counts by browser name. On 30 December the checker called itself `Firefox/19.0`. People's
      downloads should be `Microsoft-Delivery-Optimization`, but that is a guess until some are seen. See whether the checker still comes.
- [ ] Make a private R2 bucket, `molecam-releases`, bound to `molecam-site`. The first request for a listed version copies the file from GitHub, and R2 checks it against the
      SHA-256 in `FILES` as it is stored. Every later request is answered from R2, so GitHub counts nothing.
- [ ] If R2 fails or the file is not there yet, pass it on from GitHub as today. A download must never fail because of this.
- [ ] **Nothing the Store sees may change:** the same two addresses, the same bytes and SHA-256, no redirect, and the same answers to HEAD and to pieces. Keep every test in `store.test.mjs`.
- [ ] Count in `molecam-counts`, only for the start of a file, as `store` or `checker` by the browser's name. Keep only the number, never the name or the address.
- [ ] Check both addresses live: whole file, pieces, HEAD, SHA-256. Check that GitHub's count does not move.
- [ ] The privacy policy, "Downloads and links": the file no longer comes from GitHub, and Store downloads are counted by day and version. Change its date.
- [ ] `site/README.md`, and step 9 of [RELEASING.md](RELEASING.md#each-release) if it changes.
- [ ] The dashboards: `docs/OPERATIONS.md` in the private `molehome/ruxleyhq-ops`, "When MoleCam is in the Microsoft Store".

## Decided against
- **Counting updates apart from downloads** (the owner, 30 December 2026): a copy that updates itself counts as a download, as it does today. Nothing to change.
