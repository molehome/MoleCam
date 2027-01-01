# Contributing

Thanks for helping. The most useful thing you can send is how MoleCam behaves with your webcam, your laptop and your video calls, because the tests can't cover those.

## Reporting a problem or an idea

[Open an issue](https://github.com/molehome/MoleCam/issues), with the log if you can. Or see [molecam.fyi/support](https://molecam.fyi/support), which needs no GitHub account. Issues are public, so leave out pictures and details you don't want seen. For anything to do with security or privacy, see [SECURITY.md](SECURITY.md) instead.

## Changing the code

Send a pull request. [Build and test](README.md#build-and-test) says how, and [docs/BACKLOG.md](docs/BACKLOG.md) has what is planned. Two things to know first:

- Nothing but the updater may go online, and a test fails the build if anything else could.
- List anything you use from elsewhere in [NOTICE.md](NOTICE.md), with its licence. Code under the GPL can't be used.

## Credit

Reports and ideas count as much as code. Anyone who sends a useful bug report, idea, test, document or change can be thanked in the README's Contributors table, which follows the
[All Contributors](https://github.com/all-contributors/all-contributors) specification. Nobody is listed yet, so the table isn't there. Being listed gives no access to the repository. Would you rather not be listed, or under another name? Say so in your issue or pull request, at any time.

The maintainer decides who is added, and for what. The list is `.all-contributorsrc`. Don't edit the table by hand: with Node 22.22 or later, run this and send both files in a pull request.

```bash
npx @all-contributors/cli@7.2.2 add THEIR-GITHUB-NAME bug,ideas
```

The [emoji key](https://allcontributors.org/en/project/specification/emoji-key) has the words to use.

**The first person to be added:** put this in `README.md`, above the licence, before running the command.

```markdown
## Contributors

Thank you to everyone who has helped:

<!-- ALL-CONTRIBUTORS-LIST:START - Do not remove or modify this section -->
<!-- ALL-CONTRIBUTORS-LIST:END -->
```
