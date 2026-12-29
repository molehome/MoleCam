# Code signing policy

**Status, 29 December 2026: we have a certificate, and have not released anything signed with it yet.** Version 0.8.1 is to be the first. The
[steps that use it](docs/RELEASING.md#once-the-windows-certificate) have been rehearsed, but not yet with the real certificate. Versions up to
0.7.0 are not signed for Windows, so Windows cannot say who made them.

**The publisher that Windows should show is `Open Source Developer Oliver Bell`.** The certificate is from [Certum](https://www.certum.eu/en/), a
certificate authority in Poland, which checked who he is. A signature says who made a file, and that nobody has changed it since. It does not say that the file is
safe, and Windows may still warn you while the certificate is new. The [README](README.md#install) says what that warning means, and how to check
a download.

From version 0.6.1, each release also has a build record, signed by GitHub, that ties the setup program to the commit and workflow that made
it. [Anyone can check it](README.md#check-where-it-was-built). It is not a Windows signature, and Windows takes no notice of it.

This policy applies to every signed release.

## Who does what
| Role | Who | What they do |
|---|---|---|
| Author | [molehome](https://github.com/molehome) | Decides what goes in. Most of the code is written by Claude, Anthropic's AI model, at molehome's direction |
| Reviewer | [molehome](https://github.com/molehome) | Reviews every change offered by anyone else before it is merged |
| Approver | [molehome](https://github.com/molehome) | Approves each signing by hand. No AI or automation may approve one |

Everyone with one of these roles must use two-factor sign-in for GitHub and for the signing service.

## What gets signed
- Only files built from this repository: `MoleCam.exe`, `MoleCamUpdate.exe`, `MoleCamSource.dll`, the setup program and its uninstaller
- Only the very files that the build made and tested. The release compares each with a fingerprint that the build noted, and stops if one differs
- Only from a release tag on `main`, built by [the public workflow](.github/workflows/build.yml) on GitHub's own machines, with every
  test passed
- Only by the one certificate named in [`tools/release/certificate.psd1`](tools/release/certificate.psd1), after the approval above. The
  release stops if signing changed anything in a file besides its signature
- Never something that goes straight to everyone. A signed release is published as a pre-release, which MoleCam does not offer. molehome checks
  the signed file, and then makes it the latest by hand
- Never other people's files. ONNX Runtime and the Visual C++ runtime ship as Microsoft signed them

## Privacy
The full privacy policy is at [molecam.fyi/privacy](https://molecam.fyi/privacy). In short:

This program will not transfer any information to other networked systems, except to look for updates. Once a day, and when you ask, a
separate program, `MoleCamUpdate.exe`, downloads a small file from this repository's releases on GitHub. If you accept an update, it
downloads that too. GitHub sees your internet address, as with any download, and that the request came from MoleCam. Nothing else is
sent. GitHub counts these downloads, and molehome uses the total to estimate how many copies are in use. To turn the daily look off, clear **Look for updates once a day** in MoleCam's settings.

The app itself, which sees your camera, has no network code. Every build is searched for any, and watched for connections while it runs.
Pictures from your webcam are never saved. The log holds events, timings and the name of your webcam, and hand measurements if you ask for
them, and stays on your computer. If you choose a picture of your own for others to see, Windows' file window opens in a second process that
never has the camera, and MoleCam keeps a copy of the picture on your computer.

MoleCam's AI engine, Microsoft's ONNX Runtime, can report to Microsoft about itself and the computer. MoleCam turns that off as the engine starts. [The
README](README.md#the-ai-engine-and-microsoft) says what we found and what may be left. The build fails if any shipped file except `MoleCamUpdate.exe` is
found to have a way to the network.

## What installing changes
The setup program needs administrator rights. It copies files to Program Files, registers a camera with Windows, adds
a Start menu entry, and restarts Windows' camera services. [Uninstalling](README.md#remove) removes all of it. It does not change your firewall,
though [you can block the app there yourself](README.md#block-it-in-your-firewall).

## If something is wrong
Report a bad signature, or a signed file that misbehaves, as [SECURITY.md](SECURITY.md) describes. We will stop offering the file,
and ask for the certificate to be revoked if need be.
