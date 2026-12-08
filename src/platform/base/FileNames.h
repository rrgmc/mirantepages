#pragma once

namespace mirantepages::platform {

// Whether the usual file systems ignore the case of file names: on Windows
// and macOS. Implemented in FileNames_<system>.cpp.
bool fileNamesIgnoreCase();

} // namespace mirantepages::platform
