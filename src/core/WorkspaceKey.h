#pragma once

#include <QString>

namespace mirantepages {

// A name for a workspace that is safe inside a folder name, a settings key
// or a key store's key: the workspace's id when it is a plain name of
// letters, digits, "_" and "-", or empty; else "h-" and the first 16
// hexadecimal digits of its SHA-1, since an id is synced data and may hold
// "/" or "..". See docs/plans/m8-plugins-network.md#device-settings.
QString workspaceKey(const QString &workspaceId);

// Whether s is a plain name: letters, digits, "_" and "-", not empty.
bool isPlainName(const QString &s);

} // namespace mirantepages
