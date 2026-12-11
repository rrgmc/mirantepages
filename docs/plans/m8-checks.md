# M8 Plugins, phase 2: checks by hand

Run each on macOS, Windows and Linux, in a release build, with plugins turned on, and with a second instance (`--workspace`, `--settings`, `--web-data`) as the second computer where a check says so. The plugin is `tests/data/plugins/net-check/`: a page with one button per `fetch` case, against the public GitHub API, and a token field kept with `secrets`. Its hosts are `api.github.com` and `avatars.githubusercontent.com`. A GitHub personal access token with no scopes is enough for the token checks. The code plan is [m8-plugins-network.md](m8-plugins-network.md).

## Installing

- [ ] Installing `net-check` shows its two hosts and the permissions `fetch` and `secrets`, each with its meaning.
- [ ] A copy of its manifest with `hosts` emptied shows "It asks for fetch but names no host, so it cannot reach any."

## fetch

- [ ] **Zen** shows a line of text, and **Markdown** shows `<p><strong>bold</strong></p>`.
- [ ] **Rate limit** shows 60 without a token.
- [ ] **Avatar** shows GitHub's image.
- [ ] **Not found** shows status 404, not an error.
- [ ] **Not listed** and **Redirect elsewhere** show `hostNotAllowed`; **Plain HTTP** and **Forbidden header** show `badRequest`; **Timeout** shows `timeout`.
- [ ] **Six at once** shows six answers.
- [ ] With the network off, **Zen** shows `network`.
- [ ] Unloading the tab while **Six at once** runs, then opening it again, works, and the log shows no warning about a reply after the page closed.

## secrets

- [ ] Saving a token shows "Token: set (N characters)", and **Rate limit** then shows 5000.
- [ ] The token survives closing the tab group and restarting the app.
- [ ] The token is in the system's key store under the service "Mirante Pages plugins": Keychain Access on macOS, Credential Manager's Windows Credentials on Windows, Passwords and Keys (Seahorse) on Linux. Its key starts with the settings file's secrets id, then the workspace's id, `net-check` and `token`.
- [ ] `workspace.mirantepages`, the task files and the settings file hold the name `token` at most, never its value.
- [ ] **Large secret** stores 16,384 characters and reads them back, and refuses 16,385 with `tooLarge`. On Windows this checks QtKeychain's limit of Credential Manager.
- [ ] A second workspace on the same instance shows "Token: not set"; a token saved there does not change the first workspace's.
- [ ] The second instance, on the same workspace, shows "Token: not set": its settings file has its own secrets id.
- [ ] **Remove** shows "Token: not set", and the entry is gone from the key store.
- [ ] macOS, release build signed with the Developer ID: saving and reading the token shows no keychain prompt.
- [ ] Linux, in a session without a Secret Service or KWallet (for example, with `gnome-keyring-daemon` stopped and no KWallet): saving the token shows `unavailable`, and no file in the settings or web data folders holds it.

## The Plugins dialog

Opened with File > Plugins….

- [ ] **Forget Secrets…** is enabled for `net-check` while it keeps a token in any workspace, and disabled after **Remove** in every workspace.
- [ ] **Forget Secrets…** asks, then removes the tokens of both workspaces; the open pages show "Token: not set" after reloading.
- [ ] **Uninstall…** of `net-check` with a token kept shows the check box "Also forget its secrets on this computer", off. Leaving it off: the dialog then shows a row "net-check", "Not installed; secrets kept", with only **Forget Secrets…** enabled. Installing again finds the token.
- [ ] Uninstalling with the box ticked removes the token from the key store, and no row stays.
- [ ] Uninstalling a plugin without secrets, such as `hello`, asks the question of phase 1, without a check box.

## Packages

- [ ] Linux: `dpkg-deb -f mirantepages_*_amd64.deb Depends` names `libsecret-1-0`, and the package installs and runs the checks above on a fresh Ubuntu.
- [ ] macOS and Windows: the installed app runs the checks above without any new file next to it.

## Results

The boxes are ticked once every system passes.

- **macOS 27, 2026-12-11**, with the signed and notarised `v1.5.0` package installed in `/Applications`, and two instances (`--workspace`, `--settings`, `--web-data`) on a new workspace, with a second workspace for instance A. Every check of Installing, fetch, secrets and the Plugins dialog passes, with these notes:
  - Saving and reading the token showed no keychain prompt. QtKeychain logs "The application has no keychain access group entitlement (e.g. no application identifier); using the file-based keychain." at start: it keeps the secrets in the login keychain, where Keychain Access shows them.
  - In the second workspace, a newly added Net Check tab stayed blank until another tab was chosen and then it again. The tab group was empty: the first view put in an empty tab group showed before the tab group listened to it, so it never loaded. Fixed in `TabGroupView`, with a test; not checked again by hand yet.
  - The key store entries were read with `security dump-keychain`, without their values; after **Forget Secrets…** and **Uninstall…** with the box ticked, none was left, and the settings file held no secret names.
  - The checks for a Linux session without a key store, and the `.deb` on a fresh Ubuntu, need Linux. The release workflow of `v1.5.0` checked that the `.deb` depends on `libsecret-1-0`.
- **Windows 11, 2026-12-11**, with the release build of master at 1c86de9, started from `build\release\bin`, and two instances (`--workspace`, `--settings`, `--web-data`) on a copy of the sample workspace, with a new workspace for instance A's second. Every check of Installing, fetch, secrets and the Plugins dialog passes, with these notes:
  - **Large secret** stores 16,384 characters and reads them back, past Credential Manager's 2,560 bytes for one entry, and refuses 16,385 with `tooLarge`. No entry is left after it.
  - The key store entries were read with `cmdkey /list`, without their values: the target is the key, then `@Mirante Pages plugins`. After **Forget Secrets…** and **Uninstall…** with the box ticked, none was left, and the settings file held no secret names.
  - The log, written with `QT_FORCE_STDERR_LOGGING=1`, showed no warning about a reply after unloading the tab during **Six at once**.
  - A second copy of the sample workspace is the same workspace, with the same id, and shares its secrets: the second workspace must be a new one.
  - The second instance warns that the global hotkey could not be registered each time its Settings is accepted, as the first instance holds it.
  - No file appeared in `build\release\bin` while the app ran. The installed app from the setup is not checked yet.
- **Linux**: not checked yet.
