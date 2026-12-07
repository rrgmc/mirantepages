# 0005. Item kinds in an internal registry

- Status: Accepted
- Date: 2026-12-07

## Context

The first kinds are Web page and Markdown. More may follow.

## Decision

Each kind is a class that implements `ItemKind`, registered in one list in this repository.

## Alternatives

- **Mirante's compiled-in modules**, in separate repositories pinned by a manifest. Useful when others write modules, but far more build machinery than one person's app needs.

## Consequences

- Adding a kind is a class, one line and its tests.
- Items of a kind unknown to an older build are kept unchanged and shown as placeholders.
