# molecam.fyi

The website: a page that shows what MoleCam does and where to download it, a support page and a privacy policy. It is a Cloudflare Worker, `molecam-site`.

| | |
|---|---|
| `public/index.html`, `site.css` | The page |
| `public/privacy.html` | The privacy policy, for the app and the site. Change its date whenever it changes |
| `public/support.html` | How to get help. Every "tell us" on the site links here, not to GitHub issues. The Microsoft Store listing links to it, so keep its address. Its answers repeat the main README's "If something goes wrong" |
| `public/site.js` | The television: a drawing of a call that acts out each signal. It never uses the visitor's camera |
| `public/moon.mjs` | Gives the moon at the top tonight's shape, from the visitor's own clock. Nothing is sent |
| `public/img/` | Every picture. `art/draw.mjs` draws them all but the Store's badge; change that, not the files. Each arm must start at his shoulder or in front of his body, never at the edge of the picture. `site.js` swings every arm from the shoulder and elbow, so keep the elbows there and in `draw.mjs` the same. Before drawing a pose, look at photographs or video of people doing it |
| `public/img/microsoft-store-*.svg` | Microsoft's own badge, from [its badge page](https://apps.microsoft.com/badge), and not drawn by `draw.mjs`. Light for dark backgrounds, dark for light ones. Never alter it. At least 32px tall, a quarter of its height clear all round, and always a link to the listing. It is kept here, not fetched from Microsoft, so that visitors' addresses do not go there. If Microsoft changes its badge, fetch both files again |
| `public/fonts/` | Caprasimo and Hanken Grotesk, under the SIL Open Font License |
| `src/contact.mjs`, `public/sent.html` | The support form, and the page after it |
| `src/count.mjs` | Counts clicks on the download button, and downloads for the Microsoft Store |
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
  refuses GitHub's address, which redirects, and refuses one address for two packages, so there are two for the same file. The Worker answers from its own copy of the GitHub release's file (next point).
  Every release is added to `src/store.mjs`: step 9 of [RELEASING.md](../docs/RELEASING.md#each-release). A test fails if `RELEASED` is not there. Never take away or change one.
- **The copies** are in the private R2 bucket `molecam-releases`, as `<version>/MoleCam-setup.exe`. The first request for a version is passed on from GitHub and makes the copy, which R2 refuses
  unless its SHA-256 is the one in `src/store.mjs`. After that GitHub is not asked, so its count of downloads does not move. If R2 fails, GitHub's file is passed on as before: a download never fails because of this.
- **Counting them.** The start of each file adds one to `molecam-counts`, as `checker` if the browser calls itself `Firefox/19.0`, which is Microsoft's checker, and as `store` for anything else.
  `curl`, which is our own testing, is not counted. The name is only looked at, never kept. The checker fetched both addresses about every ten minutes while MoleCam was in review. Its last
  visit seen was at 13:14 UTC on 31 December 2026, the day MoleCam was approved, so expect it back with each new submission. Until that day all of these were part of GitHub's count. Anything passed on from GitHub is counted there, not here. A download is not an install: Partner Center reports those.
- **The download button** goes to `/get/<version>`, which adds one to the D1 database `molecam-counts` and sends the browser on to GitHub's file. It holds a number for each day, version and
  source (`website`, `store` or `checker`), and nothing about who clicked. A click counts only if the browser says that it came from this website, which leaves out most bots. It is a click, not a finished
  download. If the database fails, the download still works. The privacy policy says this: keep the two in step.
- **The support form** becomes one email, through Cloudflare Email Service. Nothing is kept or logged. The Worker's secrets `MAIL_TO` and `MAIL_FROM` say where it goes and who
  it is from, and are set in Cloudflare, never here. `MAIL_FROM` must be on a domain that Cloudflare already sends for. Each internet address gets three messages a minute.
- The domain itself sends and receives no mail.
