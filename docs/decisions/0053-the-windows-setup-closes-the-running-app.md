# 0053. The Windows setup closes the running app

- Status: Accepted
- Date: 2026-12-09

## Context

CPack's NSIS setup replaces the files in place. When Mirante Pages runs, Windows keeps its executable and DLLs open, the setup cannot write them, and it stops with an error until the app is closed. favdir's setup avoids this with `taskkill /F /IM favdir.exe` before installing and in its uninstaller. Mirante Pages cannot simply copy that: it saves the open tabs, the sidebar and the window, and a note's last typing, only when it quits, closes or hides to the tray, and writes entity files 500 ms after a change. `taskkill /F` ends it without any of that. Chrome also starts the extension's host, `mirantepages-host.exe`, from the same `bin` folder, and it can run with the app closed.

## Decision

- **`--quit`**: a start with this option sends `{"quit":true}` to the running instance over its single-instance connection ([web views](../web-views.md#profiles)) and waits, for up to ten seconds, until that instance ends. The instance answers, quits as the tray's Quit does, which saves first, and keeps the connection open until its `SingleInstance` goes, last of all. The start takes no lock and makes no folder, as the setup runs it elevated. With nothing running it returns at once.
- **The uninstaller** runs `"$INSTDIR\bin\mirantepages.exe" --quit`, then `taskkill /F` on `mirantepages.exe` and `mirantepages-host.exe` for what is left. The setup runs the old version's uninstaller before it installs, so an upgrade from a version that has this closes the app gracefully.
- **The setup** only runs the two `taskkill /F` before it installs. An older app, such as 1.0.0, does not know `--quit` and would show an error, and its uninstaller has already run.

## Alternatives

- **`taskkill /F` alone, as favdir**: loses what the app saves only when it quits.
- **`taskkill` without `/F`**: sends `WM_CLOSE`, which hides the window to the tray instead of quitting.
- **A named mutex and a "close Mirante Pages and click Retry" message**, as Inno Setup's `AppMutex`: asks the user to do what the setup can do, and leaves the host running.
- **Windows' Restart Manager**: needs an NSIS plugin, and the app would have to handle `WM_QUERYENDSESSION` as a request to quit.

## Consequences

- An upgrade from 1.0.0 still force-closes the app, since only the setup's `taskkill` runs. The first upgrade from a version with `--quit` saves first.
- An app that asks "Some changes could not be saved. Quit anyway?", or does not quit within ten seconds, is ended anyway.
- `taskkill /IM` also ends copies run by other users of the computer, whose files are the same ones.
