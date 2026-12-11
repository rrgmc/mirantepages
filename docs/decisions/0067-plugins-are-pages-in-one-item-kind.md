# 0067. Plugins are web pages in one general item kind

- Status: Accepted
- Date: 2026-12-10

## Context

Some work worth following is not a page with a useful address: a list kept inside another app, such as the messages marked "for later" in a chat service, or a view that joins data from several places. Code for such things inside the app would be site-specific. An earlier version of the app showed that code of that kind grows until the app is hard to change, and [decision 0062](0062-no-workarounds-for-one-site.md) already keeps workarounds for one site out of the app.

The [plugin system research](../research/plugin-system.md) describes the design that this and the following records decide.

## Decision

Site-specific code lives in plugins, never in the app. A plugin is a web page made of HTML, JavaScript and CSS, with nothing for the app to compile.

One general item kind, `plugin`, shows a plugin's page in a tab. Its config names the plugin and holds the plugin's own data for that item. The view is heavy, like a web page's, so tab groups, focus, staged loading and the memory policy treat it as they treat web pages.

Plugins cannot change the app's own interface: menus, the sidebar and the toolbar stay the app's.

## Alternatives

- **Plugins as local programs**, started by the app and serving a page on `localhost`. Any language and full access, but the app would manage processes, each computer would need the runtime, and the app could not sandbox them. A user can already run such a program and add its address as a web page item.
- **Scripts inside the app**, run with `QJSEngine`. No separate page, but the app would need an API for everything the script draws, with no HTML or CSS.
- **An item kind per plugin.** Each plugin would register a kind, but kinds are compiled into the app's registry ([decision 0005](0005-item-kinds-in-an-internal-registry.md)), and one general kind needs no change to it.
- **Site-specific code in the app**, as before. Rejected for the reason above.

## Consequences

- The app knows plugins, never the sites they talk to. Decision 0062 keeps holding for the app itself.
- A plugin tab behaves like any other tab, so no tab, focus or memory code changes for plugins.
- Plugins need a package format, a way to reach the app, a sandbox and a trust model, which records 0068 to 0076 decide.
