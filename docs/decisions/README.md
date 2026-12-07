# Decision records

Each file records one design decision: what was decided, what else was considered, and why. A record is not rewritten after it is accepted. A later change gets a new record that supersedes it, and the old one's status becomes "Superseded by NNNN". The format is Mirante's.

"Proposed" records were made while writing the plan and wait for the user's review.

## Index

| No. | Decision | Status |
|---|---|---|
| [0001](0001-qt6-in-its-own-repository.md) | Qt 6 in its own repository, copying from Mirante | Accepted |
| [0002](0002-files-in-a-synced-folder.md) | One JSON file per entity in a synced folder | Accepted |
| [0003](0003-tab-groups-only-in-tasks.md) | Tab groups live only in tasks | Accepted |
| [0004](0004-tab-groups-and-items-in-the-task-file.md) | Tab groups and items are stored in their task's file | Proposed |
| [0005](0005-item-kinds-in-an-internal-registry.md) | Item kinds in an internal registry | Accepted |
| [0006](0006-several-open-tab-groups-as-top-tabs.md) | Several open tab groups, as top tabs | Accepted |
| [0007](0007-saved-address-changes-only-on-request.md) | The saved address changes only on request | Accepted |
| [0008](0008-profiles-as-in-mirante.md) | Login profiles, as in Mirante | Accepted |
| [0009](0009-three-platforms.md) | macOS, Windows and Linux | Accepted |
| [0010](0010-native-messaging-for-the-extension.md) | The extension talks to the app through native messaging | Accepted |
| [0011](0011-english-only-first.md) | English only in the first version | Accepted |
| [0012](0012-extension-sends-tabs-selections-and-chrome-groups.md) | The extension sends the current tab, the selected tabs or a Chrome tab group | Accepted |
| [0013](0013-destination-picker-and-inbox.md) | A destination picker, and an Inbox | Accepted |
| [0014](0014-open-in-chrome-through-the-extension.md) | Open in Chrome through the extension, else by starting Chrome | Proposed |

## Template

```markdown
# NNNN. Title

- Status: Proposed | Accepted | Superseded by NNNN
- Date: YYYY-MM-DD

## Context

What problem or need led to this decision.

## Decision

What was decided, in a few sentences.

## Alternatives

Other options and why they were not chosen.

## Consequences

What becomes easier or harder because of this decision.
```
