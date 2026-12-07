# 0008. Login profiles, as in Mirante

- Status: Accepted
- Date: 2026-12-07

## Context

Work and personal accounts of the same site need separate logins.

## Decision

The workspace has a list of named profiles. A group chooses one; a tab group or an item may choose its own; otherwise the default applies. Each profile is a persistent `QWebEngineProfile`. Logins stay on each computer.

## Alternatives

- **One shared login store.** Simpler, but only one account per site.

## Consequences

- Mirante's `ProfileManager` and its dialog can be copied, with one more level in the lookup.
- The user signs in once per profile on each computer.
