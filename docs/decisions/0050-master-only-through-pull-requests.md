# 0050. `master` takes changes only through pull requests with a passing `CI result`

- Status: Accepted
- Date: 2026-12-08

## Context

Until now finished branches were merged into `master` locally and pushed, and CI ran on every branch push. Several sessions work in the repository at once, and a local merge could reach `master` without any CI run. The `personal-rules` plugin calls this stage `established`.

## Decision

- A GitHub ruleset on `master` requires a pull request, allows only merge commits, forbids force pushes and deletion, applies to administrators too, and requires the check `CI result` on a branch that is up to date with `master`.
- Work reaches `master` through a pull request merged with `gh pr merge --merge`.
- CI runs on pull requests and on pushes to `master`, no longer on pushes to other branches, so a branch with a pull request is not built twice. The tiers of decision 0033 are otherwise unchanged.
- The release workflow still builds and tests every system itself (decisions 0031 and 0033), so it does not call CI before publishing.

## Alternatives

- **Keep local merges.** Fastest, but nothing stops a merge that was never built.
- **Also run CI on branch pushes.** Doubles the runs of every branch that has a pull request.

## Consequences

- A change waits for the Linux run of its pull request before it can be merged, and for a rerun when `master` moved in between.
- `.github/personal-rules.yml` records `stage: established`.
