# Code signing policy

**Status, 26 December 2026: MoleCam is not signed yet.** We applied on that day to the [SignPath Foundation](https://signpath.org),
which signs open-source software for free. It has not accepted or endorsed MoleCam. Until it does, check a download's SHA-256
as the [README](README.md#install) describes.

From version 0.6.1, each release also has a build record, signed by GitHub, that ties the setup program to the commit and workflow that made
it. [Anyone can check it](README.md#check-where-it-was-built). It is not a Windows signature, and Windows takes no notice of it.

If it accepts, this policy applies to every signed release, and this line will appear here and beside each download:

> Free code signing provided by SignPath.io, certificate by SignPath Foundation

Windows will then show **SignPath Foundation** as the publisher, not MoleCam.

## Who does what
| Role | Who | What they do |
|---|---|---|
| Author | [molehome](https://github.com/molehome) | Decides what goes in. Most of the code is written by Claude, Anthropic's AI model, at molehome's direction |
| Reviewer | [molehome](https://github.com/molehome) | Reviews every change offered by anyone else before it is merged |
| Approver | [molehome](https://github.com/molehome) | Approves each signing by hand. No AI or automation may approve one |

Everyone with one of these roles must use two-factor sign-in for GitHub and SignPath.

## What gets signed
- Only files built from this repository: `MoleCam.exe`, `MoleCamUpdate.exe`, `MoleCamSource.dll`, `molecam-probe.exe`, the setup program and its
  uninstaller
- Only from a release tag on `main`, built by [the public workflow](.github/workflows/build.yml) on GitHub's own machines, with every
  test passed
- Never other people's files. ONNX Runtime and the Visual C++ runtime ship as Microsoft signed them

## Privacy
The full privacy policy is at [molecam.fyi/privacy](https://molecam.fyi/privacy). In short:

This program will not transfer any information to other networked systems, except to look for updates. Once a day, and when you ask, a
separate program, `MoleCamUpdate.exe`, downloads a small file from this repository's releases on GitHub. If you accept an update, it
downloads that too. GitHub sees your internet address, as with any download, and that the request came from MoleCam. Nothing else is
sent. GitHub counts these downloads, and molehome uses the total to estimate how many copies are in use. To turn the daily look off, clear **Look for updates once a day** in MoleCam's settings.

The app itself, which sees your camera, has no network code, and the installer adds a firewall rule that blocks it. Your pictures are never saved. The log holds events, timings and
the name of your webcam, and hand measurements if you ask for them, and stays on your computer.

ONNX Runtime can report usage in some versions. MoleCam uses one that has no network code, and the build fails if any shipped file
except `MoleCamUpdate.exe` could reach the network.

## What installing changes
The setup program needs administrator rights. It copies files to Program Files, registers a camera with Windows, adds a firewall rule and
a Start menu entry, and restarts Windows' camera services. [Uninstalling](README.md#remove) removes all of it.

## If something is wrong
Report a bad signature, or a signed file that misbehaves, as [SECURITY.md](SECURITY.md) describes. We will stop offering the file,
help SignPath Foundation look into it, and ask it to revoke the certificate if need be.
