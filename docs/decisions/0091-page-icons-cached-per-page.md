# 0091. Page icons cached per page, with the host's as a fallback

- Status: Accepted
- Date: 2026-12-12

## Context

The pages' own icons are cached on this computer so a tab, the sidebar, the switcher and the Inbox show a page's icon before it loads. The cache kept one icon per host, replaced by every page of the host that loaded.

Some sites show a page's state in its icon. GitHub shows a repository's CI result: a red cross on a repository whose last run failed. Once such a page loaded, every item of the host showed its icon, so all the GitHub items in the sidebar looked as if their CI had failed when one had.

## Decision

Each page keeps its own icon, by its address without its scheme, user, fragment and trailing `/`, in `pages/` under the cache's folder, named for the SHA-1 of that address.

Each host keeps one icon more, in `hosts/`, for its pages that never loaded on this computer: the icon of its first page that loads, replaced only by its home page's (the path empty or `/`). A page shows its own icon, else its host's.

The cache moves from `icons/` to `page-icons/` in the app's local data folder, and the app deletes `icons/`, whose host icons may be the ones this decision is about.

## Alternatives

- **One icon per host, kept from the first page.** Simple, but if that page showed a state, every page of the host would show it until the cache was deleted.
- **One icon per host, from the host's `/favicon.ico`.** It is the site's usual icon, but it needs a download of its own, and many sites declare a different icon in their pages.
- **Per page only, with no host icon.** Correct, but a page that never loaded on this computer, as on a new computer after a sync, shows the generic icon.
- **Storing the icon under the item's saved address as well as the page's.** It would follow redirects, but navigating inside the tab would give the saved address another page's icon.

## Consequences

- A page whose icon shows its state shows it alone; its host's other pages keep their own icons.
- A page that never loaded here may still show another page's icon, its host's first, until it loads or the home page loads.
- The cache holds one file per page that loaded, more than one per host. The files are small and in the app's local data, never synced.
- The icons cached before this change are deleted once, so tabs show the generic icon until their pages load again.
