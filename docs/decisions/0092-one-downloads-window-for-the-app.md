# 0092. One downloads window for the whole app, as Chrome's downloads list

- Status: Proposed
- Date: 2026-12-13

## Context

A download asked where to save the file and then showed nothing more. The user could not see its progress, pause or cancel it, or find the file afterwards. Downloads start from pages in the main window, the Inbox preview and every profile, so a list kept by one window would miss some of them.

## Decision

The app keeps one list of downloads, `DownloadList`, fed by `ProfileManager`, which sees every download of every profile. One Downloads window shows it, as Chrome's downloads page does:

- The newest download first, under a heading per day: Today, Yesterday, then the date.
- Each row shows the file's icon, its name, the address it came from and its state. A download in progress shows a progress bar, its speed, its size and the time left, with Pause or Resume and Cancel. A finished one opens with a click on its name and has Show in Folder. A cancelled or failed one says so, and a failed one of this session can be retried. A file deleted since shows "Deleted". The `×` at the end of a row removes it from the list, never the file.
- A search field filters by name and address. Open Downloads Folder and Clear All are at the top.
- View > Downloads opens it: `Ctrl+J`, or `Command+Option+L` on macOS, as in Chrome.
- A Downloads button shows on the toolbar once a download starts in this session. While downloads run, a ring around its icon shows their progress.
- The list is kept on this computer, in `downloads.json` in the web data folder, up to 200 downloads. A download still running when the app stops is kept as cancelled.
- Quitting while downloads run asks first, since quitting cancels them.

Downloads still ask where to save the file, as before.

## Alternatives

- **A list in each window.** Downloads from the Inbox preview or another workspace would be missing, and two lists would disagree.
- **A popup under the toolbar button, as Chrome's download bubble.** It shows the last few downloads well, but a full list is needed anyway; the button opens the window instead.
- **Saving straight to the download folder, as Chrome does by default.** It would change what users already know, and is a separate decision.
- **Resuming downloads after a restart.** Qt WebEngine can resume only a download of the running app.

## Consequences

- Every download can be watched, paused, cancelled and found again.
- `downloads.json` holds the addresses of downloaded files on this computer. It is never synced, and Clear All removes from it every download that does not run.
- Show in Folder needs code per system, in `src/platform/`.
