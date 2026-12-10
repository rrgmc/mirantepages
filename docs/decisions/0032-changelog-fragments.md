# 0032. Changelog fragments in changelog.d

- Status: Proposed; the fragment check superseded by [0067](0067-no-fragment-required-by-ci.md)
- Date: 2026-12-08

## Context

`CHANGELOG.md` was edited directly, which works while one session works at a time. Several branches that each edit the top of `CHANGELOG.md` conflict when they are merged. Mirante keeps fragments, and the `personal-rules` plugin, which sets the repository rules, counts a changelog with fragments as a standard feature.

## Decision

- Every change that people who use the app would notice adds one file to `changelog.d/`, named `<branch>.<type>.md`, where the type is a section of Keep a Changelog: `added`, `changed`, `deprecated`, `removed`, `fixed` or `security`. [changelog.d/README.md](../../changelog.d/README.md) says how.
- `CHANGELOG.md` is not edited by hand. A release merges the fragments into the section of its version and deletes them.
- The section of 0.1.0 already in `CHANGELOG.md` stays as it is.
- When pull requests start, a pull request without a user-visible change gets the label `no-changelog`, and CI checks the rest for a fragment.

## Alternatives

- **Edit `CHANGELOG.md` directly**, as before. Simple, but parallel branches conflict on its first lines.
- **Notes from commit messages.** Commit messages are written for developers, not for the people who use the app.

## Consequences

- Branches no longer conflict on the changelog.
- A release has one more step, merging the fragments, which `/personal-rules:release` does.
