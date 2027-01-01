# Notes for Claude

The owner does not write code: Claude makes the changes in chat. Starting fresh? Read [docs/HANDOVER.md](docs/HANDOVER.md) first.

- **This repository is public.** Never put the owner's own email address, his work details, pictures of him, or the details of an unfixed
  security problem in it. Security notes stay in private, as [SECURITY.md](SECURITY.md) says.
  By his choice, the privacy policy names him, and gives `alert@toutdit.com` as the contact.
- **Keep the docs in step, in the same commit:** `README.md`, `CODE_SIGNING.md`, `site/public/privacy.html` (the privacy policy, for the app
  and the site: change its date too),
  `docs/RELEASING.md`, `NOTICE.md` for anything used from elsewhere, and `site/public/index.html`, which repeats much of the README.
- **Only the owner releases.** He makes the tag and approves the signing. Never ask for, or handle, the signing key.
- **Never publish a claim that has not been checked.** Say what the tests do not cover: a real webcam, Teams and Zoom.
- **Every release updates the website, every time.** Its news goes in **What's new** with the version number, and the page is checked after
  the release. See `docs/RELEASING.md`.
- **Every release goes to the Microsoft Store too** (the owner, 30 December 2026): add its addresses to `site/src/store.mjs`, check them, and give him both to
  submit. Step 9 of "Each release" in `docs/RELEASING.md`. Never change or remove an address that has been submitted.
- **Pushing to `main` deploys the website** if `site/` changed, and builds the app if anything else did (about 35 minutes, on ARM and Intel).
- One chat at a time should change this repository. Fetch before starting: another may have been here.
- When what MoleCam does changes, its entry in the private project register changes too (`molehome/ruxleyhq-ops`, `projects.js`).
- Do not copy code or pictures from [Slipring](https://github.com/AhsanAyaz/slipring): it is under the GPL.
- **When an issue or pull request is dealt with, suggest a credit** for the README's Contributors table. The owner says yes or no before anyone is added ([how](CONTRIBUTING.md#credit)).
- **Ideas and work for later go in [docs/BACKLOG.md](docs/BACKLOG.md),** with the date. The owner asked for this record. It is public, so no security problems there.
