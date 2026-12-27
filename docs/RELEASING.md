# Releasing

MoleCam looks at the newest release here and offers to install it. It believes a release only if it is signed with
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

## Each release
1. Set the version in `CMakeLists.txt`, and write its news at the top of **What's new** in `site/public/index.html`, marked
   `data-from="1.2.3"`. The build fails without it. The website shows it by itself once that version is out, and not before. Mark anything else
   on the page that changes with the release in the same way, or with `data-until`. Wait for the build of `main` to pass.
2. Tag that commit. On GitHub: **Releases > Draft a new release**, make the tag, for example `v1.2.3`, on `main`, tick **Set as a
   pre-release** and publish. It is empty, and nobody is offered it yet. Without that tick, molecam.fyi warns people
   off it until the files arrive. Or push the tag with git. GitHub builds and tests it all again.
3. GitHub then asks for approval. Look at the run, and choose **Review deployments > Approve**. No AI or automation may do this.
4. GitHub records where the setup program was built. If that fails, nothing is published: run the job again. Then the setup program, `update.txt`, `update.sig`, and the website's copies of those two, `site.txt` and `site.sig`, are added, and it becomes the newest release. Each copy of MoleCam notices within a day,
   and [molecam.fyi](https://molecam.fyi) within minutes of its next visitor.
5. **Look at [molecam.fyi](https://molecam.fyi/#new)** and see that it has the new version and its news. A release is not finished until it does. The first visitor after
   five minutes still gets the old page, so load it twice. Then set `RELEASED` in `site/src/index.js` to the new version: it is what the page goes by
   when GitHub does not answer.
6. Give [VirusTotal](https://www.virustotal.com/gui/home/url) the setup program's download address, or the file itself. From an address it scans the
   file too, a few minutes later. The website and the release link to its report,
   and the link leads nowhere until this is done. Look at the result, and report a false alarm to the scanner that raised it.
7. Check the build record of the published file, as the [README](../README.md#check-where-it-was-built) describes.

To stop a bad release, make it a pre-release, or delete it, or publish a newer one. Then change the number in `_release4` in `site/src/index.js`, so that
the website forgets it at once. MoleCam never goes back to an older version.

## The actions the build uses
Each is pinned to an exact commit in `.github/workflows`, with its version beside it, because a tag such as `v5` can be moved to other code.
They do not update themselves. To update one, look up the commit of its new version, and change both.

## What the files say
`update.txt` holds the version, and the size and SHA-256 of the setup program. `update.sig` signs those exact bytes: ECDSA on the curve
P-256 with SHA-256, 64 bytes, r then s. `tools/release/sign.ps1` writes both.

`site.txt` and `site.sig` are the same two files under other names. molecam.fyi checks them against its own copy of the public key, in
`site/src/release.mjs`, and warns people off a release that lacks them or fails. If you ever change the key, change it there as well: a
test fails if the two differ.
