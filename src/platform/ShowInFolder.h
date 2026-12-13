#pragma once

#include <QString>

namespace mirantepages::platform {

// Opens the system's file manager on the folder that holds path, with the
// file selected: Finder on macOS, File Explorer on Windows, and on Linux the
// file manager that answers org.freedesktop.FileManager1, else the folder
// alone. A missing file opens its folder, if that exists. Implemented in
// ShowInFolder_<system>.cpp.
void showInFolder(const QString &path);

} // namespace mirantepages::platform
