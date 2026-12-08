#pragma once

// Registry keys for the tests of the native messaging host's registration, so
// that no test touches Chrome's own keys. Windows has the registry, in
// TestRegistry_windows.cpp; elsewhere these do nothing, in
// TestRegistry_macos_linux.cpp, and HostRegistration ignores the empty key.

#include <QString>

namespace mirantepages::test {

// The key for one test's registration, named <name> under
// HKEY_CURRENT_USER\Software\rrgmc-mirantepages-tests; empty elsewhere.
QString testRegistryKey(const QString &name);

// Removes the key testRegistryKey(name) names, then the tests' key once no
// other test uses it.
void removeTestRegistryKey(const QString &name);

// Points the key at a manifest, as another copy of the app would. True where
// there is no registry.
bool pointRegistryKeyAt(const QString &key, const QString &manifestPath);

} // namespace mirantepages::test
