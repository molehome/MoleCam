# Releasing

MoleCam looks at the latest release here, never at a pre-release, and offers to install it. It believes a release only if it is signed with
molehome's key, so replacing the files of a release is not enough to get something installed.

**The key is only as safe as the GitHub account.** It is kept as a secret in this repository's `release` environment, so someone who took
over the account, or GitHub itself, could sign an update. Two-factor sign-in and the approval below are what stand in the way.

## Once: make the key
1. On your own computer, run `tools/release/new_key.ps1` in PowerShell. It puts the private half on the clipboard and prints the public
   half.
2. In GitHub, open **Settings > Environments > New environment** and call it `release`.
   - Tick **Required reviewers**, add yourself, untick **Allow administrators to bypass**, and press **Save protection rules**. Reload
     the page to see that it was saved: without a reviewer, a release goes out unasked.
   - Under **Deployment branches and tags**, choose **Selected branches and tags** and add a rule with **Ref type: Tag** and the pattern
     `v*`. A branch rule looks the same, and blocks every release.
   - Under **Environment secrets**, add `UPDATE_KEY` and paste the private half.
3. Save the private half in your password manager too, then clear the clipboard. If Windows' clipboard history is on (Windows key + V),
   clear that as well.
4. Put the public half in `update/key.h`.

**If the private half is lost,** nobody can update: everyone has to install the next version by hand. **If it leaks,** replace it the
same way, release, and tell people to install that version by hand.

## Once: the Windows certificate
Windows' own signature says who made a program. It is separate from the update key above: MoleCam's updater goes by the key, and Windows by
the certificate. The certificate is from [Certum](https://www.certum.eu/en/) and stays in Certum's cloud. An independent tool,
[ssign](https://github.com/Le-Syl21/ssign), signs with it. **Whoever has the login secret can sign as molehome**, so guard it like the
update key, and never put it in a chat or an online QR reader.

1. When Certum has issued the certificate, start activating its SimplySign app. A page shows a QR code. **Before closing that page,** save
   the text inside the code, which starts with `otpauth://`, in your password manager. Then scan it with the app.
2. In GitHub, open **Settings > Environments > release**. Under **Environment secrets**, add `CERTUM_OTP`, with that whole text, and
   `CERTUM_EMAIL`, with the email address of the Certum account. Not under **Secrets and variables > Actions**, where every build could
   use them. Clear the clipboard.
3. Put the certificate's serial number and its exact name in `tools/release/certificate.psd1`. Neither is secret. Until then, a release
   stops before it publishes anything.

If the QR code went straight into 1Password, the text is there: edit the entry, copy all of the one-time password field, and cancel.

**The certificate was issued on 29 December 2026 and runs out on 29 December 2027.** Files signed before then stay signed, because each signature says
when it was made. For a new certificate, change `certificate.psd1`, and the name in `CODE_SIGNING.md`, `README.md` and the website if it differs.

**If the secret leaks,** ask Certum to revoke the certificate and to issue a new QR code.

**How a release is signed.** `tools/release/make_signed.ps1` signs our programs, makes the setup program from them, and signs that and its
uninstaller. After each file it checks that only the signature was added, and that Windows accepts it, from that certificate and with the
time. The release job then installs the result, checks the installed files, and removes them. Every ordinary build rehearses all this with a
throwaway certificate, in the job **rehearse signing**. A rehearsal cannot try Certum itself: only a real release does.

**What is signed is what was built.** Each job that makes something notes a fingerprint of it (`tools/release/fingerprint.ps1`), and the jobs
that use it compare it first: the two packages, and ssign itself. The fingerprints travel as text, apart from the files.

**ssign is fixed to one version** in `tools/release/get_ssign.ps1`, whose code was read on 28 December 2026, but not that of the libraries
it uses. It is built where there are no secrets. Read what changed before moving to a newer one. Its output is never shown, so a failure
gives only a short reason.

## The virus scan
`tools/release/scan.mjs`, tried against a pretend VirusTotal by `tests/scan.test.mjs`. It needs the owner's VirusTotal key, `VT_API_KEY`, under **Settings > Secrets and variables >
Actions**. The key can only ask VirusTotal things, so it does not wait for approval as the signing secrets do. For a new one, see
[VirusTotal](https://www.virustotal.com/gui/my-apikey).

**Go easy on VirusTotal.** The free key allows 4 calls a minute and 500 a day. The scan makes at most 3 a minute and 200 in a run, one run at a time. It reads
the reports that exist before it asks for work, does not queue a file twice in one run, and when told to slow down it waits, then stops. Keep it so, leave an hour between runs, and do not run it on
ordinary builds. The free key is [not for commercial products](https://docs.virustotal.com/reference/public-vs-premium-api): look at that again if MoleCam ever costs money.
What it is given becomes public, so only ever give it files that are public already.

## Each release
1. Set the version in `CMakeLists.txt`, and write its news at the top of **What's new** in `site/public/index.html`, marked
   `data-from="1.2.3"`. The build fails without it. The website shows it by itself once that version is out, and not before. Mark anything else
   on the page that changes with the release in the same way, or with `data-until`. Wait for the build of `main` to pass.
2. Tag that commit. On GitHub: **Releases > Draft a new release**, make the tag, for example `v1.2.3`, on `main`, tick **Set as a
   pre-release** and publish. It is empty, and nobody is offered it yet. Without that tick, molecam.fyi warns people
   off it until the files arrive. Or push the tag with git. GitHub builds and tests it all again.
3. GitHub then asks for approval. Look at the run, and choose **Review deployments > Approve**. No AI or automation may do this.
4. GitHub signs MoleCam for Windows, tries the result, and records where the setup program was built. If that fails, nothing is published: run the
   job again. Then it adds the setup program, `update.txt`, `update.sig`, and the website's copies of those two, `site.txt` and `site.sig`. **It is
   still a pre-release:** no copy of MoleCam is offered it, and molecam.fyi does not mention it. But anyone can see and download it on GitHub.
5. **Check the signed file while it is a pre-release:**
   - **VirusTotal is asked by itself.** The release starts a run of its own, [Virus scan](https://github.com/molehome/MoleCam/actions/workflows/scan.yml), whose page
     ends with a table for all seven signed files. It fails if a scanner objects, or if there is no full answer: at least 40 scanners, and Microsoft among
     them. The release links to the setup program's report. The website does not, since 31 December 2026: the owner's choice. Report a false alarm to the scanner that raised it.
   - To run the scan again, choose **Run workflow** on that page and give the tag. That is always safe: it signs and publishes nothing, and asks VirusTotal only for
     what is missing, and for a new look at a file that was flagged more than an hour ago. The files inside the setup program are there for 30 days.
   - Each signed program inside the setup program is at the bottom of the run's page as well, for 30 days, under **Artifacts**, to see which one a scanner
     objects to. You have to be signed in to GitHub. Their SHA-256s are on the same page. Send [Microsoft](https://www.microsoft.com/wdsi/filesubmission)
     only what is flagged. Its form takes up to 500 MB.
   - Check its build record, as the [README](../README.md#check-where-it-was-built) describes.
   - Download it on a real PC and see whether Microsoft Defender objects. In its **Properties > Digital Signatures**, look for the publisher. Do not
     install it, or there is nothing left to try the update with.
   - If something is wrong, stop here. Nobody was offered it. Fix it and use a new version number.
6. **Make it the latest.** On GitHub, edit the release, untick **Set as a pre-release**, tick **Set as the latest release**, and choose **Update
   release**. Only the owner does this. Each copy of MoleCam notices within a day, and [molecam.fyi](https://molecam.fyi) within minutes of its next
   visitor.
7. **Try the update at once,** before most people are offered it. On a PC with an older version, open MoleCam's Settings and choose **Look now**, then
   **Install**. Then use it in a real call. The older version does the updating, so its messages are the old ones: up to 0.7.0, "Not
   genuine" can also mean that antivirus took the download away.
8. **Look at [molecam.fyi](https://molecam.fyi/#new)** and see that it has the new version and its news. A release is not finished until it does. The first
   visitor after five minutes still gets the old page, so load it twice. Then set `RELEASED` in `site/src/index.js` to the new version: it is what the
   page goes by when GitHub does not answer. In the same commit, do the first part of step 9, or the website's tests fail.
9. **Send it to the Microsoft Store, every time.** The Store does not notice a new release by itself, and until this is done new people there get the old one.
   - **Give it addresses.** Add the version to `FILES` in `site/src/store.mjs`, with the size and SHA-256 that this prints, and push to `main`:

         gh api repos/molehome/MoleCam/releases/latest --jq '.tag_name, (.assets[] | select(.name == "MoleCam-setup.exe") | .size, .digest)'

   - **Check both addresses** once they are live. Each must give the file straight away, with no redirect and that SHA-256:
     `https://molecam.fyi/download/1.2.3/MoleCam-setup.exe` for x64, and `https://molecam.fyi/download/1.2.3/arm64/MoleCam-setup.exe` for arm64.
     The first download makes the website's own copy, which it then serves, so fetch the whole file **twice** and check both.
     It is one file, but Partner Center refuses the same address twice, and any address that redirects, as GitHub's do.
   - **Only the owner submits.** In [Partner Center](https://aka.ms/submitwindowsapp), open the app and choose to update the submission. On **Packages**, give each
     of the two packages its new address. The rest stays as it was: EXE, English (en-gb), and
     `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /RESTARTEXITCODE=3010`. In **Store listings**, fill in **What's new**, and change the text or pictures if they are
     out of date. Then submit.
   - **From then on the file at those addresses must never change,** and the addresses must stay, old versions too.
   - Copies that came from the Store are updated by MoleCam itself, like all the others: the Store does not update EXE apps.

**Do not run the release job again after step 6.** It would make the release a pre-release once more, with a newly signed file. The Store would then have a
file that is not the one it approved.

To stop a bad release, make it a pre-release, or delete it, or publish a newer one. Then change the number in `_release5` in `site/src/index.js`, so that
the website forgets it at once. That stops new offers. MoleCam never goes back to an older version, so whoever has it already needs a newer one.

## Keeping things up to date
The owner wants everything that MoleCam is made of and built with to be current. Look before each release. Each is fixed to an exact version on purpose, so
none of them moves by itself.

| What | Where its version is | On 29 December 2026 |
|---|---|---|
| ONNX Runtime | `CMakeLists.txt`, with the SHA-256 of the NuGet package | 1.32.0, the newest |
| GitHub's actions | `.github/workflows`, by commit | The newest of each |
| `puppeteer-core`, for the tests | `tests/package-lock.json` | 26.3.0, the newest |
| ssign | `tools/release/get_ssign.ps1` | 0.1.13, the newest. Read what changed before moving |
| Inno Setup | None: GitHub's Windows machines come with version 6 | Version 7 is out. See `docs/BACKLOG.md` |

**ONNX Runtime can report to Microsoft,** so for each new version, before it goes in:
1. Read `Privacy.md` in the package, and what the release notes say about telemetry.
2. Change `ORT_VERSION` and `ORT_HASH`, and the version in `NOTICE.md`, `README.md` (two places, with the date and the link) and `site/public/privacy.html` (the link).
3. Let the whole build run. `tests/no_network.py` looks in the Windows file for a way to send, `tests/webcam.ps1` for connections and saved reports, and
   `tests/engine_quiet.sh` checks on Linux that the switch still works, after checking that it can see a report when it is left on.
4. **If one of them fails, do not loosen it to get past.** Find out what changed. If the engine cannot be kept quiet, the owner decides what to do, and the
   README, the website and the privacy policy must say what it does before it is released.

**GitHub's actions** are pinned to a commit, with the version beside it, because a tag such as `v5` can be moved to other code. To update one, look up the
commit of its new version, and change both.

**`puppeteer-core`** is fixed with everything it needs in the lockfile. To update it:
`npm install --prefix tests --package-lock-only --save-exact --ignore-scripts puppeteer-core@latest`.

## What the files say
`update.txt` holds the version, and the size and SHA-256 of the setup program. `update.sig` signs those exact bytes: ECDSA on the curve
P-256 with SHA-256, 64 bytes, r then s. `tools/release/sign.ps1` writes both.

`site.txt` and `site.sig` are the same two files under other names. molecam.fyi checks them against its own copy of the public key, in
`site/src/release.mjs`, and warns people off a release that lacks them or fails. If you ever change the key, change it there as well: a
test fails if the two differ.
