# 0095. A focus tab group's group is chosen in its dialog

- Status: Proposed
- Date: 2026-12-14

## Context

[Decision 0085](0085-a-group-filter-in-the-toolbar.md) gave focus tab groups a `group` field: the group the filter showed when each was made. Focus tab groups made before that change, or with All Groups, have no group and show only with All Groups. Nothing in the app could change the field afterwards. With one group chosen, the Focus section showed none of the user's existing focus tab groups, and the only way to bring one back under a group was to make it again.

## Decision

The New and Edit Focus Tab Group dialog has a **Group** box. It lists "No group (All Groups only)" first, then every group in sidebar order. A new focus tab group starts with the group the filter shows, as before, and the box can choose another. Editing changes the `group` field only when the box changes.

A group that is not in the workspace, as one made on another computer and not synced yet, shows as "(unknown group)" and is kept until another is chosen, as in the project dialog.

## Alternatives

- **Focus tab groups with no group shown under every group.** Existing ones would come back without work, but one meant for another group would stay in sight everywhere. Decision 0085 rejected this for the Inbox for the same reason.
- **A focus tab group with no group shown when its items belong to the chosen group.** No new control would be needed, but the rule is unclear when the items come from several groups, and decision 0085 rejected filtering by the items' groups.

## Consequences

- A focus tab group can move between groups, as a project can. One moved out of the chosen group leaves the Focus section at once and, if it shows, the page area.
- Inbox entries still keep the group they were made with; filing an entry is how it reaches another group.
