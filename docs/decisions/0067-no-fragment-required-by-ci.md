# 0067. CI does not require a changelog fragment

- Status: Proposed
- Date: 2026-12-10

## Context

[0032](0032-changelog-fragments.md) gave a pull request without a user-visible change the label `no-changelog`, and CI failed the others when they added no fragment. Most pull requests here change CI, tooling or the docs, so the label was needed on most of them, and a pull request opened without it failed until it was added. Version 0.12.0 of the `personal-rules` plugin, which this repository's CI calls, dropped the requirement and the label.

## Decision

- CI no longer fails a pull request that adds no fragment. Its changelog check still fails a fragment with a wrong name or no content, and a change to `CHANGELOG.md` outside a release.
- Adding a fragment for every change that people who use the app would notice stays the rule, for the author to follow, as [changelog.d/README.md](../../changelog.d/README.md) says.
- The label `no-changelog` is deleted.

This replaces the last point of 0032; the rest of 0032 stands.

## Alternatives

- **Keep the label and the check**, by staying on `personal-rules` 0.11.0. Each later version of the plugin would have to be skipped too.

## Consequences

- Pull requests without a user-visible change need no label.
- A user-visible change merged without a fragment is no longer caught by CI; the author and the review must catch it.
