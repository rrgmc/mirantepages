#pragma once

namespace mirantepages::platform {

// Makes the app's own folder the working folder, on Windows. Qt WebEngine
// fails to start, and the app ends, when the working folder is
// C:\Windows\System32, which Explorer gives an app it starts by its path, as
// the setup's "Run Mirante Pages" does. Paths on the command line must be
// made absolute first. Nothing elsewhere. See docs/external-bugs.md.
void moveToAppFolder();

} // namespace mirantepages::platform
