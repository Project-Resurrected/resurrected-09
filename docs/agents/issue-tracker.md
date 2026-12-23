# Issue tracker: GitHub

Issues and specs live in GitHub Issues for `Project-Resurrected/resurrected-09`.
Use the `gh` CLI from this repo.

## Conventions

- Before creating issues, verify the target with `gh repo view --json nameWithOwner`.
- Create: `gh issue create --title "..." --body-file <file>`.
- Read: `gh issue view <number> --json number,title,body,labels,comments`.
- List: `gh issue list --state open --json number,title,body,labels`.
- Comment: `gh issue comment <number> --body-file <file>`.
- Labels: `gh issue edit <number> --add-label "..."` or `--remove-label "..."`.
- Sub-issues: `gh issue create --parent <parent> ...`, or
  `gh issue edit <parent> --add-sub-issue <child>`.
- Dependencies: `gh issue edit <child> --add-blocked-by <blocker>`.
  A ticket is startable when all blockers are closed.
- Close: post an explanation, then run `gh issue close <number>`.

Use files containing actual newlines for multiline bodies.
File issues only in the user's repository.

## Pull requests as a triage surface

**PRs as a request surface: no.**

## Skill operations

“Publish to the issue tracker” means create a GitHub issue.
“Fetch the relevant ticket” means read the GitHub issue.
