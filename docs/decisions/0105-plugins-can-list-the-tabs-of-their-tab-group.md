# 0105. Plugins can list the tabs of their tab group

- Status: Proposed
- Date: 2026-12-22

## Context

A plugin knows only its own item: `app.info` has its `itemId`, and no call tells it about any other. The user keeps the merge requests of one piece of work in a tab group, and wants a plugin tab in that group that shows the last CI status of each. The plugin can reach the service with `fetch` and keep a token with `secrets`, but it cannot learn which merge requests the group holds. Pasting their addresses into the plugin works, but the list must be kept by hand each time the group changes.

## Decision

The plugin API gains `app.tabs`, which needs a new permission, `tabs`:

```js
const { group, tabs } = await app.tabs.list();
// group: { name: "Partial Implementation", focus: false }
// tabs:  [{ itemId: "…", kind: "web", titlePrefix: "REVIEW:", title: "Draft: …", url: "https://…" }, …]

const stop = app.tabs.onChanged(({ group, tabs }) => render(group, tabs));
```

- **Which tabs.** The items of the tab group that shows the page, in tab order, the plugin's own item included. In a focus tab group, they are the items of its visible references, whatever their home. A plugin item in focus has two pages ([decision 0083](0083-an-item-in-focus-keeps-its-home-page.md)), and each lists the group it is shown in. Temporary tabs are left out.
- **What each entry has.** `itemId`, `kind`, `titlePrefix` (`""` when none), `title`, and `url`: the item's saved address, or `null` for an item without one, such as a note. A user name or password in the address is removed. Nothing else of the item is given: no note text, no other plugin's `data`, no profile.
- **Changes.** `onChanged` calls its listener with the new list when any of these values changes, here or on another computer. Several changes at once give one call. It returns a function that stops the calls, as `data.onChanged` does.
- **Read only.** The call cannot add, change, move or open a tab.
- **Errors.** `notPermitted` without the permission, and `unavailable` where no tab group shows the page, as in the Inbox's previews.
- **The install dialog** describes the permission as "the titles and addresses of the tabs in its tab group".

`apiVersion` stays 1, since nothing existing changes. An app without this call refuses a manifest that asks for `tabs`, as for any unknown permission. A plugin that uses it sets `minAppVersion` to the first version that has it; the app checks that first, so an older one says which version is needed.

### In the code

- `PluginBridge` adds `tabs.list` to `knownMethods()` and `neededPermissions()`, and a `tabsChanged` page event, sent only to a plugin with the permission, and only when the list differs from the one the page last had, as `dataChanged` is.
- `ItemContext` gains a call that gives the list, or nothing where there is no tab group. `TabContext` asks its `TabHost`, since only the host knows whether a tab group or a focus tab group shows the page. `TabGroupView` answers it from the model, and takes each address from `ItemKind::address()`.
- `TabGroupView` tells its views when its tabs change, through a new `ItemView` call that does nothing by default, as `configChanged()` reaches them now.
- `parseManifest()` and `PluginInstallDialog` learn the permission, and `api.js` and `docs/plugins.md` the calls.

## Alternatives

- **No permission.** Titles and addresses of other tabs can be private, and a plugin with `fetch` can send them to its hosts. The install dialog should say so.
- **The page's current address** instead of the saved one. It would change as the user follows links, is not known for a page never loaded, and tells the plugin what the user reads. The saved address is what the item stands for.
- **The whole task, or the workspace.** More than this use needs, and more to trust a plugin with. Items from several tasks can be gathered in a focus tab group.
- **Only addresses that match patterns in the manifest**, as Chrome's host permissions do. It would give a plugin less, but adds a pattern language to the manifest, for plugins the user writes ([decision 0069](0069-installing-is-the-only-trust-decision.md)).
- **A merge request status built into the app.** It would tie the app to one service, which is what plugins are for.

## Consequences

- A plugin can be about its tab group, such as a CI status page for its merge requests, and follows the group with no list to keep.
- Titles and addresses come from synced data, so a plugin must treat them as untrusted input, as `data`: check them, and show them as text.
- A plugin with both `tabs` and `fetch` can send the list to the hosts of its manifest. Installing is what approves that.
- A page that saved an address with a secret in its path or query shows it to the plugin.
