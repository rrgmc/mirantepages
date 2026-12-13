# 0094. A setting chooses the download folder, as Chrome's Location

- Status: Proposed
- Date: 2026-12-13

## Context

Since [decision 0093](0093-downloads-save-straight-to-the-folder.md), downloads go straight to the system's download folder. That decision left out a setting for another folder. Users who keep downloads elsewhere, such as on another disk or in a synced folder, had to turn on "Ask where to save each file" and choose each time.

## Decision

Settings has a "Download folder" row, as Chrome's Location: the folder's path, **Change…**, which asks for a folder, and **Use Default**, which goes back to the system's download folder. The choice is kept on this computer. Choosing the system's folder by hand is the same as the default.

Downloads go to the chosen folder, and the save dialog of "Ask where to save each file" starts there. A chosen folder that is missing is made. One that cannot be made or written, such as one on a disk that is not there, gives way to the system's download folder for that download, and the setting stays. The Downloads window's **Open Downloads Folder** opens the folder that downloads go to.

## Alternatives

- **No setting; only "Ask where to save each file".** One more step for every download.
- **Turn the setting back to the default when the folder cannot be used.** A disk that is away for a while would lose the user's choice.
- **Refuse the download when the folder cannot be used.** The user would lose the file; Chrome falls back too.

## Consequences

- Downloads can go to any folder without a dialog.
- A folder that comes and goes, such as one on an external disk, sends downloads to the system's folder while it is away. The log says so.
