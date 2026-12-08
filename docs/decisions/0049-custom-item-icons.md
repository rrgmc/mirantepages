# 0049. Items may have a custom icon: a brand logo or an image file, per item or per host

- Status: Proposed
- Date: 2026-12-08

## Context

The sidebar showed every web page with the web page kind's line icon. Tabs showed the page's own icon (favicon), cached by host, but the sidebar did not use that cache, so a task with many Jira and GitLab pages was a column of identical globes.

The page's icon is not always enough:

- Internal tools, pages behind a sign-in and some sites have no useful favicon.
- Every page of one host has the same favicon, so it cannot tell a Jira board from a Jira issue.
- Some people prefer the app's quiet line icons to the pages' colours.

Which icons are needed depends on the work: Jira and GitLab for one person, other tools for the next. A fixed set drawn for the app would never cover them.

## Decision

**Page icons everywhere.** The sidebar's item rows, the switcher and the Inbox list show the page's cached icon, as tabs already did. A new setting of this computer, "Show the pages' own icons", on by default, turns page icons off everywhere; web pages then show the line icon of their kind.

**Custom icons.** An item may have an icon of its own, `icon` in its stored data. It is one of:

- `logo:<slug>`: a brand logo of [Simple Icons](https://simpleicons.org), drawn in the brand's colour. Simple Icons has about 3,400 logos under the CC0 licence. The app compiles them in, from `resources/brands/simple-icons.json`, which `tools/make-brand-icons.mjs` builds from the `simple-icons` npm package.
- `image:<file>`: an image file the user picked: PNG, JPEG, SVG, ICO or another format Qt reads, at most 1 MB. The app copies it into the workspace's `icons/` folder, named by a hash of its content, so it syncs with the workspace and two computers that add the same file write the same name.

**Host icons.** The workspace may give a host, such as `jira.mycompany.com`, an icon, in `hostIcons` of `workspace.mirantepages`. Every web page of that host without an icon of its own shows it. The item dialog sets it with "Use for every page of <host>".

**Order.** An item shows the first of these that it has:

1. its own icon;
2. its host's icon;
3. its page's icon, when "Show the pages' own icons" is on: the icon of the loaded page, else the one cached for its host;
4. its kind's line icon.

An icon that cannot be drawn, such as an unknown slug or an image file that has not synced yet, is skipped.

## Alternatives

- **Only the page's icon in the sidebar.** Covers Jira and GitLab when their pages load, but not pages without a useful favicon, and cannot tell pages of one host apart.
- **More line icons drawn for the app.** Each new tool would need a new drawing and a release.
- **Font Awesome's brand icons.** About 500 logos, and its licence (CC BY 4.0) asks for attribution. Simple Icons has seven times as many, with no conditions.
- **Downloading logos when chosen.** Smaller app, but the picker would need the network, and logos chosen on one computer would need fetching on the next. The logos add about 4.7 MB of JSON, less once compressed into the app, small next to Qt WebEngine.
- **Image files kept on this computer only.** Simpler, but a custom icon would show on one computer and not the next.
- **Host icons in a list in Settings.** Settings holds this computer's options, and host icons belong to the workspace. The item dialog already shows the host, so setting it there needs no new window.
- **Host patterns, such as `*.atlassian.net`.** More powerful, but each Jira site is usually one host, and exact hosts are easy to explain.

## Consequences

- An older app keeps `icon` and `hostIcons` as unknown fields and shows the icons it knew. No schema version changes.
- Image files are never deleted by the app, even when no item uses them any more. They are small.
- Changing host icons on two computers at the same time makes a conflict copy of `workspace.mirantepages`, as other workspace changes do.
- A logo whose brand is removed from a later Simple Icons release is skipped: the item shows its host's icon, else its page's icon.
- Brand logos are trademarks of their owners. They are shown only to the person who chose them.
