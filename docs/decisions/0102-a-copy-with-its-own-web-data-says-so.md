# 0102. An instance with its own web data folder says so, and leaves the sign-in item alone

- Status: Proposed
- Date: 2026-12-21

## Context

`--web-data <folder>` runs a second instance beside the usual one: to check sync with `--settings`, or to try a build while the installed app runs. The two looked the same, in the title and the tray, so it was easy to work in the wrong one. Settings… also offered "Start Mirante Pages when I sign in" in both, but the system keeps one sign-in item for the app: turning it on in a build being tried registered that build's executable, without the folder, in place of the installed one. The Qt 6 app guide asks a test copy to show its folder in the title and tray and to keep off machine-wide state such as the login item.

## Decision

- An instance started with `--web-data` shows "Mirante Pages (<folder>)", with the folder in the system's form, wherever the title shows the app's name, and as the tray's tooltip.
- Its Settings… does not offer starting at sign-in; the usual instance keeps that choice.
- Nothing changes without `--web-data`: the lock's name, the title and the sign-in item are as before.
- Only the first instance serves the extension and registers its host, as before ([browser extension](../browser-extension.md)).

## Alternatives

- **A separate `--test` flag.** `--web-data` already is what makes a second instance possible; a flag of its own would be one more thing to pass.
- **Keep the sign-in option, with the folder in the sign-in item's arguments.** The system keeps one item per app, so the usual instance would lose its own.

## Consequences

- Plugin secrets stay shared without `--settings`: their names are in the settings, and the key store is the computer's. The command-line help in [ui.md](../ui.md#command-line) says so.
- A second instance's global hotkey is usually taken by the first; Settings… reports that, as for any taken hotkey.
