# 0108. Changes gather in `next`, and CI tests them when they are promoted to `master`

- Status: Accepted
- Date: 2026-12-23

## Context

Each change went to `master` in a pull request of its own, and CI ran for the pull request, for the merge queue and for the push to `master`. Most changes are small, so many runs tested little. Pausing CI ([decision 0107](0107-ci-can-be-paused.md)) stopped the runs, but then `master` took changes that no CI had tested. The user wants little CI, and a `master` that holds only what CI tested. The `personal-rules` plugin has a mode for that, the integration branch.

## Decision

- Pull requests go into the branch `next`. They start no CI: the author runs the tests locally, and lists in `untested.d/<branch>.md` what they could not test.
- A **promotion** is one pull request that brings what `next` holds to `master`. It is made only when the user asks, with `/personal-rules:promote`.
- CI runs on a promotion, on a release tag, and when started by hand. A promotion tests Linux, and the extension when it or the app's code changed. The labels `ci:macos` and `ci:windows` add a system, and `ci:full` adds all of them. The files in `untested.d/` say which labels are worth it.
- `CI result` fails on any other pull request into `master`, unless it has the label `hotfix`, for an urgent fix. Only the user adds that label.
- The ruleset on `master` requires a branch that is up to date with `master`, and has no merge queue. `next` has a ruleset of its own: pull requests only, merge commits only, no force push, no deletion, and no required check.
- No workflow reads `CI_PAUSED`. A pause would let any pull request into `master` untested, and CI now runs only when the user asks for something that needs it.
- The default branch stays `master`.

This supersedes decisions 0033 and 0107. [Decision 0050](0050-master-only-through-pull-requests.md) still holds for the ruleset's protection of `master`; when CI runs, and which pull requests `master` takes, are as above. Releases still build and test every system themselves (decision 0031).

## Alternatives

- **Keep the merge queue, and pause CI when it costs too much.** While CI is paused, nothing tests `master`.
- **Test every pull request on Linux only, and the other systems once a day.** Many small changes still start a run each.

## Consequences

- `next` can be broken on a system where nobody tested, above all Linux, until a promotion finds it.
- A system that no label named, and that nobody tested locally, can be broken on `master` until a release finds it. The release then publishes nothing.
- The website is published when a promotion that changes it is merged.
- No run on `master` keeps the caches fresh, so the first run of a promotion compiles more. A run by hand on `master` fills them.
