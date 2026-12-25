# Branches and releases

The flow is PD2 Resurrected's: work lands on `next`, `main` is the last release, and promoting `next` to `main` publishes.

| Branch | What it is | How it changes |
|---|---|---|
| `next` (default) | development; every ticket branch starts here and its PR targets it | squash merge, with `tests` green |
| `main` | stable: the last release | a merge commit from the promotion PR only, with `tests` green |

A change players notice adds a file to `changelog.d/`: one bullet, `- ` and a plain sentence, with its issue number.

## Make a release

1. **Prepare.** Actions > `release-pr` > Run workflow, with `patch`, `minor`, `major` or a version
   (a higher `X.Y.Z`, or the same one without its suffix). `dry_run` is on by default
   and only prints the plan. The PR it opens into `next` sets the version everywhere, folds `changelog.d/` into
   `CHANGELOG.md` and drafts `docs/release-notes/<version>.md`. Edit the notes in the PR: a rerun keeps
   them, so add later changes yourself. Squash merge it.
   By hand: `python tools/prepare_release.py --bump patch --dry-run`, and without `--dry-run` to edit the files.
2. **Check.** The game checks of what changed ([game-checks.md](game-checks.md)).
3. **Promote.** `gh pr create --base main --head next --title "chore(release): promote <version>"`, and merge it with a merge
   commit. That publishes.

The merge starts `release-auto`. It goes on only when the merge is a release (a newer version without a tag, written in every
place, with its changelog and no fragment left), its files are exactly those of the `next` commit, and `tests` was green on that
commit. It then runs `release` on it: the whole build with the table gate, the package, and the launcher's own check. Last, the
`publish` job waits for the owner's approval in the `release` environment. It makes the GitHub release public and then points the
launcher's feed at it.

A hotfix is a branch from `main` with the same preparation (`--bump patch`), merged into `main` with a merge commit. Then merge
`main` into `next` with a merge commit, or the next promotion conflicts.

## The switch

The repository variable `AUTO_PUBLISH`: `1` publishes, `dry-run` builds and checks a promotion without publishing it, and anything
else, or no variable, does nothing. `release` can always be run by hand from `main`; there `dry_run` is on by default.

## If publishing fails

- **Before the release is public** (a failed build, check or upload): there is no tag. If nothing in the repository has to
  change, use "Re-run failed jobs". If a fix is needed, merge it into `next`, run `release-pr` again when it brought a new
  fragment, and promote again: the version stays. A draft left by the earlier commit stops the publication; delete it.
- **After a promotion with `dry-run`:** set `AUTO_PUBLISH` to `1` and re-run that `release-auto` run.
- **By hand:** `release` run by hand skips `release-auto`'s checks, so make sure that `main` is a finished promotion:
  `python tools/prepare_release.py --detect HEAD^1` on it prints the version.
- **After it is public**, when only the launcher's feed is missing: download the run's `release` artifact and run
  `python <toolkit>/release/github_release.py <version> --feed <folder>` from this repository.
- Never raise the version to get past a tag that exists, and never change or delete a public release: the feed names its files.

## What the owner set up

- **Runner:** self-hosted, for this repository only, because the build needs the game and the 1.09d and 1.13c installs. It must be
  online for a release; a job waits up to a day for it. Its job-started hook is the toolkit's `tools/ci_runner_guard.ps1`,
  which refuses pull requests from forks, and Actions asks for approval for every outside contributor. Read a fork's workflow
  changes before approving its run.
- **Variables:** `AUTO_PUBLISH`; `D2R_TOOLKIT`, a toolkit checkout with CascLib and `d2r-data`; `D2R_GAME`, a D2R folder with the
  game build and D2RLoader that `release.toml` names; `D2_PATCHES`; `RESURRECTED_VALIDATE_RELEASE`, the launcher's
  `validate-release.exe`.
- **`release` environment:** `main` only, with the owner as reviewer. Its secret `LAUNCHER_FEED_TOKEN` is a fine-grained token with
  Contents: write on this repository and `resurrected-launcher`.
- **Secret `RELEASE_PR_TOKEN`:** Contents and Pull requests: write on this repository. `release-pr` needs it to open the
  PR: the organization does not let the default token do that.
- **Rulesets:** the two branches as in the table above, neither of which can be deleted or force-pushed, and `v*` tags, which only an administrator can make.
