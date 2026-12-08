# 0042. Mirante Pages opens links as a browser, through the destination picker

- Status: Proposed
- Date: 2026-12-08

## Context

The user chooses the browser of each link with Choosy, a macOS app that offers a list of browsers when a link is opened. They asked for Mirante Pages to be one of them, and then for the app to be offered as a browser on Windows and Linux too.

Each system hands a link to a browser in its own way:

- **macOS** sends an Apple event to the app the user chose, which Qt turns into a `QFileOpenEvent`. It offers an app as a browser when its `Info.plist` declares the `http` and `https` schemes. Choosy can list any app, and its list of known browsers comes from the same declaration.
- **Windows** starts the browser with the link as its first argument. An app is offered as a browser when it is registered under `StartMenuInternet` and `RegisteredApplications`, with a ProgID for `http` and `https`.
- **Linux** starts the program of the desktop file with the link in place of `%U`. A desktop file is offered as a browser when its `MimeType` lists `x-scheme-handler/http` and `x-scheme-handler/https`.

Mirante Pages keeps pages in tab groups, so a link needs a place.

## Decision

A link opened in Mirante Pages, from any of these, brings the window to the front and opens the [destination picker](../ui.md#destination-picker), titled "Add to". The tab group chosen gets one web page item per link, at its end, and shows the first of them. Cancelling the picker drops the links. Only `http` and `https` addresses are taken.

- On macOS the bundle's `Info.plist` declares `http` and `https` (`resources/macos/Info.plist.in`). The app takes `QFileOpenEvent`s with a web address.
- On Windows the NSIS setup registers the app as a browser for all users and the uninstaller removes it.
- On Linux the desktop file lists the two schemes and passes `%U`.
- On Windows and Linux the links come as command-line arguments. Windows passes the link after `--`, and every argument after the first address counts as an address, so a crafted link cannot pass options such as `--workspace`. A start that finds the app running hands them over with its workspace, as `SingleInstance` already does, lets the running app take the foreground, and exits.
- Links that come while a dialog is open wait until it closes. Links that come together share one picker.

## Alternatives

- **The Inbox.** One step, with no dialog, but each link must be filed later. The user chose the picker.
- **A new tab in the shown tab group, at once.** Fast, but it fills whichever tab group happens to be shown.
- **A temporary tab.** It would open the page at once, but a temporary tab is lost unless it is kept.
- **Registering on Windows from the app, in the user's registry, as the native messaging host is.** It would also register a build that is not installed. The setup is the usual place for this and lets the uninstaller clean up.
- **Declaring HTML files as well.** macOS and Windows would also offer the app for `.html` files, which do not fit a tab group of web addresses.

## Consequences

- Choosy, Windows' Default apps and Linux desktops offer Mirante Pages as a browser. Where the system lets it be the default browser, every link then asks for a tab group.
- A build that is not installed is not offered on Windows and Linux. On macOS, Launch Services finds any copy of the bundle, including a build's.
- The picker has no "Open without saving" choice yet; a link always becomes an item.
- If Mirante Pages is the default browser, Open in Browser without the extension opens the "Add to" picker instead of a browser, because it hands the page to the system's default browser. With a chooser such as Choosy as the default browser, the chooser asks.
