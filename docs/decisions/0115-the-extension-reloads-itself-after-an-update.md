# 0115. The extension reloads itself after an update of the app

- Status: Proposed
- Date: 2026-12-30
- Amends: [0018](0018-extension-loaded-unpacked-from-the-app.md), its consequence that the extension updates with the app

## Context

An update of the app replaces the extension's files in the folder Chrome loaded it from. Chrome keeps the old manifest and service worker until it starts again or the extension reloads. Until then, the popup and Settings asked the user to press reload at `chrome://extensions`.

`chrome.runtime.reload()` makes Chrome read the manifest and all files of an unpacked extension again. This was tried in Chrome for Testing 157.

## Decision

When the app's version in `hello` differs from the extension's, the extension calls `chrome.runtime.reload()`.

- **Once for each version of the app.** Before the reload, the extension stores the app's version in `chrome.storage.local`, and removes it when the versions match. If the versions still differ after the reload, the popup asks the user to reload the extension, as before.
- **Only at a quiet moment.** The extension waits while it sends pages or opens tabs, and while its popup or import page is open, since a reload closes them. The popup says so meanwhile.
- **With any protocol.** A `hello` with another major protocol number also leads to the reload.

## Alternatives

- **Reload at once, also with a page open.** Simpler, but the popup would close while the user chooses a tab group, and an import would stop halfway.
- **Reload whenever the versions differ.** The extension would reload forever when Chrome loaded it from another folder than the app's.
- **Compare the files and not the versions.** This would also find a changed build of the same version, but the app would have to send a fingerprint of its extension folder. Only development builds need it.

## Consequences

- After an update, the extension is up to date about a second after the app starts, without the user.
- An import page left open delays the update until it is closed.
- An extension from before this decision still needs one reload by hand, or a restart of Chrome.
- Builds between two releases have the same version and may have different files. The extension does not reload for them.
- Chrome turns off an unpacked extension when Developer mode is off, so Developer mode must stay on, as before.
