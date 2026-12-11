# 0074. Plugin secrets are kept in the system's key store

- Status: Accepted
- Date: 2026-12-10

## Context

A plugin that calls a service needs a token or key on each computer. It must never be written in the workspace, which syncs, and should not sit in plain text in a settings file that backups and other programs read.

## Decision

The API's `secrets` calls keep values in the system's key store, through the QtKeychain library: macOS Keychain, Windows Credential Manager, and Secret Service on Linux. Each secret is kept per workspace and plugin, under the workspace's `id`, so two workspaces can use two accounts of one service and a moved workspace keeps its secrets.

When the key store is not available, as on a Linux desktop without Secret Service, the calls reject with `unavailable`. QtKeychain's insecure fallback stays off, and secrets are never written in plain text. An index of secret names, without values, is kept in device settings, so **Forget Secrets** can remove them all. Uninstalling a plugin keeps its secrets unless the user asks otherwise.

## Alternatives

- **Secrets in device settings, in plain text.** No new dependency, but tokens on disk in a file others read.
- **Secrets per plugin only, shared by every workspace.** Simpler, but one account per service on a computer.
- **A plain-text fallback when the key store is missing**, as VS Code's "basic" store. VS Code's experience on Linux shows the key store is often not found, and the fallback then quietly weakens every secret.

## Consequences

- QtKeychain becomes a dependency, and on Linux the build needs `libsecret-1-dev` and the package depends on `libsecret-1-0`.
- On a Linux desktop without Secret Service, plugins that need secrets cannot keep them.
- Secrets are not synced: each computer asks for them once.
