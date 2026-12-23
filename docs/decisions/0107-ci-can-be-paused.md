# 0107. CI can be paused, and `master` leaves macOS to the merge queue

- Status: Superseded by 0108
- Date: 2026-12-22

## Context

Every pull request, merge queue entry and push to `master` starts runners. There are times when the user wants none of them, without taking away the pull requests, the ruleset or the merge queue. Version 1.1.0 of the `personal-rules` plugin has a switch for that.

The repository also merges through GitHub's merge queue, which builds every system before the merge. The push to `master` that follows built them all again, macOS included, the most expensive one.

## Decision

- The Actions variable `CI_PAUSED`, when it is `on`, pauses CI. The job `changes` of `ci.yml` is skipped, and with it every other job. `CI result` is skipped too, which the ruleset counts as passed, so merging works as before.
- `pages.yml` and `queue-cleanup.yml` obey the variable as well. A run started by hand always runs.
- `release.yml` does not read the variable: it builds and tests every system itself (decisions 0031 and 0033), so nothing is released untested.
- While CI is paused, whoever makes a change tests it locally on every system they can, and the pull request says what was not tested.
- A push to `master` no longer builds macOS, as the merge queue has built that commit. A daily run builds Linux and macOS when code reached `master` that day, to keep the caches fresh. This changes that part of [decision 0033](0033-tiered-ci.md).
- `queue-cleanup.yml` cancels the runs that the merge queue abandons after a failure.

## Alternatives

- **Disable the workflow in GitHub.** `CI result` would never report, and every pull request would wait for it forever.
- **Take `CI result` out of the ruleset.** It works, but it changes the protection of `master` each time, and forgetting to put it back goes unnoticed.
- **A setting in `.github/personal-rules.yml`.** Pausing and resuming would each need a commit and a merge.

## Consequences

- While CI is paused, a break on a system that nobody tested locally shows only at the next release, or after CI is resumed.
- The website is not published while CI is paused, unless `pages.yml` is started by hand.
- After resuming, one run on `master` by hand tests what was merged meanwhile.
