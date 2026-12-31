# molecam.fyi

The website: a page that shows what MoleCam does and where to download it, a support page and a privacy policy. It is a Cloudflare Worker, `molecam-site`.

| | |
|---|---|
| `public/index.html`, `site.css` | The page |
| `public/privacy.html` | The privacy policy, for the app and the site. Change its date whenever it changes |
| `public/support.html` | How to get help. Every "tell us" on the site links here, not to GitHub issues. The Microsoft Store listing links to it, so keep its address. Its answers repeat the main README's "If something goes wrong" |
| `public/site.js` | The television: a drawing of a call that acts out each signal. It never uses the visitor's camera |
| `public/moon.mjs` | Gives the moon at the top tonight's shape, from the visitor's own clock. Nothing is sent |
| `public/img/` | Every picture. `art/draw.mjs` draws them all; change that, not the files. Each arm must start at his shoulder or in front of his body, never at the edge of the picture. `site.js` swings every arm from the shoulder and elbow, so keep the elbows there and in `draw.mjs` the same. Before drawing a pose, look at photographs or video of people doing it |
| `public/fonts/` | Caprasimo and Hanken Grotesk, under the SIL Open Font License |
| `src/contact.mjs`, `public/sent.html` | The support form, and the page after it |
| `src/count.mjs` | Counts clicks on the download button |
| `src/store.mjs` | The setup program at an address that does not redirect, for the Microsoft Store |
| `src/index.js` | The Worker: security headers, `www` to the bare name, `security.txt`, and the newest release |

- **For every release, write its news** at the top of **What's new**, marked `data-from` with its version. The Worker leaves out whatever is marked
  for a version that is not out yet, or `data-until` one that is, so the page changes by itself on the day. A test fails if the news is missing.
- **To take the download offline,** set `HELD` to `true` in `src/index.js`, and say why in the parts marked `data-held` in `index.html`: a short
  note and a button to GitHub at the top, and a longer note under **Install it**. It was off from 28 to 29 December 2026.
- **The download looks after itself.** The Worker looks for the newest release at most every five minutes, and checks molehome's signature on it
  with the public key in `src/release.mjs`, as MoleCam does. The release's notes are not believed, since whoever can swap the setup program
  can edit those too. It reads `site.txt` and `site.sig`, never `update.txt`: GitHub's count of that is the count of copies in use.
- **What visitors see.** Signed: the download, the signed SHA-256, and a link to VirusTotal's report on that exact file. Not signed, or the files are missing: no download, and a
  warning. GitHub does not answer: the last good answer, for up to a week, or else a link to GitHub and a request to come back before running it.
- **Nothing to paste.** Fake "verification" pages that have people paste commands into PowerShell are a common way to spread malware. So the check is
  optional, short enough to type, and has no Copy button. Keep it that way, and never tell people to click past a warning without saying what it means.
- **Tests:** `node --test site/test/*.test.mjs`. GitHub runs them when the site, the key or the signing script changes.
- **Keep it true.** When a gesture, a requirement or anything about privacy or signing changes in the main README, change it here too.
- **Deploying:** push to `main`. Cloudflare Workers Builds deploys when anything in `site/` changes. A change only here does not build the app.
  This needs the Cloudflare app on GitHub to have access to this repository (GitHub: Settings > Applications).
- **Trying it:** `npx wrangler dev` in this folder.
- **Analytics:** Cloudflare Web Analytics, by the script in `index.html`. The privacy policy says what it counts: keep the two in step. Cloudflare's Bot Fight Mode adds a script of its own, which is what the
  nonce in the page's security policy is for.
- **No request logs.** Workers Logs is off in `wrangler.jsonc`, because it keeps each visitor's internet address, browser and rough location.
  To look into a fault, use `npx wrangler tail`, which shows requests live and keeps nothing.
- **The Store's addresses** are `https://molecam.fyi/download/<version>/MoleCam-setup.exe` for x64 and `/download/<version>/arm64/MoleCam-setup.exe` for arm64. Partner Center
  refuses GitHub's address, which redirects, and refuses one address for two packages, so there are two for the same file. The Worker passes the file on from the GitHub release.
  Every release is added to `src/store.mjs`: step 9 of [RELEASING.md](../docs/RELEASING.md#each-release). A test fails if `RELEASED` is not there. Never take away or change one.
- **Counting.** These downloads are part of GitHub's count of `MoleCam-setup.exe`, which the owner's dashboards read. GitHub counts every request to a release's address as a whole
  download, even for the size alone or one piece, and Windows often fetches in pieces. So the Worker asks that address only for the start of the file, and gets the other pieces from
  GitHub's storage. A download then counts about once: a little more if its pieces go to different Cloudflare locations, take over 20 minutes, or are retried. Downloads for the
  Store cannot be told apart there. During its review the Store's checker also fetches both addresses about every ten minutes, and each round adds one. Partner Center reports installs from the Store.
- **The download button** goes to `/get/<version>`, which adds one to the D1 database `molecam-counts` and sends the browser on to GitHub's file. It holds a number for each day, version and
  source (`website`), and nothing about who clicked. A click counts only if the browser says that it came from this website, which leaves out most bots. It is a click, not a finished
  download. If the database fails, the download still works. The privacy policy says this: keep the two in step.
- **What comes next for the count** once MoleCam is in the Store is item 7 of [BACKLOG.md](../docs/BACKLOG.md#7-store-downloads-counted-apart).
- **The support form** becomes one email, through Cloudflare Email Service. Nothing is kept or logged. The Worker's secrets `MAIL_TO` and `MAIL_FROM` say where it goes and who
  it is from, and are set in Cloudflare, never here. `MAIL_FROM` must be on a domain that Cloudflare already sends for. Each internet address gets three messages a minute.
- The domain itself sends and receives no mail.
