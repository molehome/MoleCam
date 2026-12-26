# molecam.fyi

The website: one page that shows what MoleCam does, and where to download it. It is a Cloudflare Worker, `molecam-site`.

| | |
|---|---|
| `public/index.html`, `site.css` | The page |
| `public/site.js` | The television: a drawing of a call that acts out each signal. It never uses the visitor's camera |
| `public/img/` | Every picture. `art/draw.mjs` draws them all; change that, not the files |
| `public/fonts/` | Caprasimo and Hanken Grotesk, under the SIL Open Font License |
| `src/index.js` | The Worker: security headers, `www` to the bare name, `security.txt`, and the newest release |

- **Nothing to do for a release.** The Worker reads GitHub's page for the newest release, at most every five minutes, and puts its version
  and SHA-256 on this one. It needs the line `SHA-256:` in the release's notes, which the build writes. It must not fetch `update.txt`: those
  downloads are counted as copies of MoleCam looking for updates. If GitHub does not answer, it uses the last it saw, or sends people to the release's page.
- **Keep it true.** When a gesture, a requirement or anything about privacy or signing changes in the main README, change it here too.
- **Deploying:** push to `main`. Cloudflare Workers Builds deploys when anything in `site/` changes. A change only here does not build the app.
  This needs the Cloudflare app on GitHub to have access to this repository (GitHub: Settings > Applications).
- **Trying it:** `npx wrangler dev` in this folder.
- **Analytics:** Cloudflare Web Analytics, by the script in `index.html`. The footer says what it counts: keep the two in step. Cloudflare's Bot Fight Mode adds a script of its own, which is what the
  nonce in the page's security policy is for.
- **No request logs.** Workers Logs is off in `wrangler.jsonc`, because it keeps each visitor's internet address, browser and rough location.
  To look into a fault, use `npx wrangler tail`, which shows requests live and keeps nothing.
- The domain sends and receives no mail.
