# 0093. Downloads save straight to the download folder, as in Chrome

- Status: Proposed
- Date: 2026-12-13

## Context

[Decision 0092](0092-one-downloads-window-for-the-app.md) kept the save dialog for every download, so a download started only after the user chose a place. Chrome saves to the download folder without asking, and shows the download in its list instead. With the Downloads window and the toolbar's Downloads button, the app can do the same.

## Decision

A download goes straight to the system's download folder, without a dialog. If a file of that name is there, or another download of this run is writing it, the download is named as Chrome names it: "report (1).pdf", "report (2).pdf" and on. A double extension such as ".tar.gz" stays whole: "backup (1).tar.gz". The folder is made if it is missing.

"Ask where to save each file", in Settings under Downloads, brings back the save dialog. It is off by default, as in Chrome, and kept on this computer.

This replaces the part of decision 0092 that kept the save dialog.

## Alternatives

- **Keep the dialog.** One more step for each download, and different from Chrome, which users know.
- **Replace the file of the same name.** It would lose a file the user may want.
- **A setting for another download folder, as Chrome's Location.** Useful, but not needed for this change; the dialog setting covers one-off places.

## Consequences

- A download starts at once. The Downloads button shows it, and the Downloads window lists it with Show in Folder.
- Repeated downloads of one file fill the folder with numbered copies, as in Chrome.
- Users who want to choose each time turn the setting on.
