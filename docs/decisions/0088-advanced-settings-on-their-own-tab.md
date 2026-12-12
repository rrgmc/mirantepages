# 0088. Advanced settings on their own tab

- Status: Accepted
- Date: 2026-12-12

## Context

The item dialog of a web page grew a row for each page setting: the [mobile version](0041-mobile-version-of-a-page.md), the [newer Chrome version](0058-each-page-can-report-a-newer-chrome-version.md) and the [automatic reload](../item-kinds.md#automatic-reload). Few pages need them, but they sit under the title and the address, which most edits change, and each new setting makes the dialog taller.

## Decision

The item dialog has two tabs when its kind has advanced settings. **General** holds the title, the address, the icon and the profile. **Advanced** holds the mobile version, the newer Chrome version and the Reload row. A later setting that few pages need goes on Advanced. The dialog opens on General, and a kind without advanced settings has no tabs.

## Alternatives

- **One form, as before.** Everything shows at once, but the dialog grows with each setting, and the rare ones crowd the common ones.
- **A "Show advanced" disclosure under the form.** It keeps one page, but the dialog changes height when opened, and the hidden rows are easy to miss.

## Consequences

- The first tab stays short, whatever settings are added later.
- Changing an advanced setting takes one more click.
