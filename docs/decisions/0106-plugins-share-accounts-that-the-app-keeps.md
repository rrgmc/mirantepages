# 0106. Plugins share accounts that the app keeps

- Status: Accepted
- Date: 2026-12-22

## Context

A plugin keeps a token with `app.secrets`, and each plugin sees only its own ([decision 0074](0074-plugin-secrets-in-the-system-key-store.md)). With several plugins for one service, such as a page of CI results and a list of reviews, both on GitLab, the user pastes the same token into each, on each computer, and again into each when it expires. Every plugin also needs its own page for asking for it.

One token per service is not enough either. The user has two owners on GitHub, a user and an organization, each with a token of its own, both used at `api.github.com`. One tab group can hold pull requests of both, so a plugin page may need both tokens at once.

## Decision

The app keeps **accounts**: tokens for a host, each entered once in the app and used by every plugin that may reach that host. A host can have several. A plugin never sees the token. It asks `fetch` to use the account, and the app adds the header.

### An account

An account has a host, such as `api.github.com`, a name for people, such as "GitHub (work)", the **owners** it is for, a token, and how the token is sent: `Authorization: Bearer <token>`, the default, or a header the user names, such as `PRIVATE-TOKEN: <token>`. Accounts are kept per workspace, as secrets are.

**Owners** are the users, organizations or groups on the service that the token is for, such as `acme`. They choose between the accounts of one host:

1. the account that lists the owner asked for, ignoring case; an owner also covers what is below it, so `acme` covers GitLab's `acme/infra`, and the longest match wins;
2. else the host's account without owners, its default;
3. else none.

An owner is in at most one account of a host, and a host has at most one account without owners. The dialog refuses a second one and names the first. The user says once which token is for whom, and every plugin follows.

| Account | Host | Owners |
|---|---|---|
| GitHub (personal) | `api.github.com` | none: the default |
| GitHub (work) | `api.github.com` | `acme` |
| GitLab | `gitlab.com` | none: the default |

The token is in the system's key store. The rest is in device settings. Nothing is synced: each computer asks once for each account.

### For the user

The Plugins dialog gets an **Accounts…** button, which lists the open workspace's accounts: name, host, owners, and the plugins on this computer that may use each. An account can be added, edited and removed there. The token field never shows a saved token; it only replaces it.

### For a plugin

The manifest asks for a new permission, `accounts`, with `fetch` and the host in `hosts`:

```js
// The account for the owner "acme" at the address's host.
const res = await app.fetch("https://api.github.com/repos/acme/site/pulls/12", { account: "acme", responseType: "json" });
// The host's default account.
await app.fetch("https://gitlab.com/api/v4/user", { account: true, responseType: "json" });

await app.accounts.list();      // [{ host, name, owners: ["acme"] }, …], only of the manifest's hosts
await app.accounts.request("api.github.com", {
  owner: "acme", name: "GitHub", help: "A token that can read pull requests and checks.",
});                             // the app's own dialog; resolves to true once saved, false when cancelled
app.accounts.onChanged((accounts) => reload());
```

- `account` is an owner, or `true` for the default. The plugin takes the owner from what it shows, such as the address of a pull request, so one page can use several accounts. When no account fits, the call rejects with a new code, `noAccount`, and the plugin shows a Connect button that calls `accounts.request`.
- `accounts.request` opens a dialog of the app, filled with what the plugin suggests and naming the plugin that asks. The user can add the owner to an account that is there already, or enter a new token. The user types the token there, not in the plugin's page. It works only for a host of the manifest, one dialog at a time, and only while the plugin's tab is shown.
- A request that uses an account cannot also set the account's header: `badRequest`. The header is dropped when a redirect leads to another host, even a listed one, as `Authorization` is now.
- A 401 is not special: it resolves with `status: 401`, and the plugin can call `accounts.request` again to replace the token.

Installing stays the only trust decision ([decision 0069](0069-installing-is-the-only-trust-decision.md)): the install dialog describes the permission as "your accounts for the hosts above, without seeing their tokens". `app.secrets` stays, for what belongs to one plugin.

## Alternatives

- **Secrets that plugins share by name**, such as `app.secrets.shared.get("gitlab")`. Much less to build, but every plugin that knows the name reads the token and can send it to any of its hosts, the names must be agreed between plugins, and each plugin still needs its own page to ask for it.
- **Secrets shared by plugins with a common id prefix or author.** The manifest is not signed, so any plugin can claim one.
- **One GitLab plugin with several pages.** No change to the app, but it holds only for plugins made together, and one plugin grows without end.
- **The token in the workspace, so other computers have it too.** Rejected in decision 0074: the workspace syncs in plain text.
- **One account per host.** Simpler, but it cannot serve the user's two owners on GitHub.
- **An account chosen in each plugin item.** The choice is made again for each plugin and tab, and a page with pull requests of two owners needs both. Accounts are also per computer, so a choice saved in the item's synced `data` would mean nothing on another.
- **Trying each account until one works.** It sends a token where it does not belong, and services answer 404 for what a token cannot see, so a wrong token looks like a missing page.

## Consequences

- A token is entered once per computer and workspace, and replaced in one place.
- A plugin's mistake cannot leak a token it never had. A plugin can still do on the host whatever the token allows.
- An owner nobody listed gets the default account, which may not see it: the service then answers 404 or 403, and the plugin should say which owner and offer `accounts.request`.
- Plugins share a token, so it needs the scopes of all of them together. A page that only reads may then run with a token that can write. A plugin that wants less can still keep its own token in `app.secrets`.
- [Signing in](../research/plugin-sign-in.md) without pasting a token could later fill an account in place of the dialog: its proposal also has the app add the token to `fetch`.
- `PluginSecrets` keeps a second set of values, not under a plugin's id. **Forget Secrets…** and uninstalling do not remove accounts; the Accounts list does.
