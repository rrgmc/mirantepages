#pragma once

#include "plugins/PluginManifest.h"

#include <QByteArray>
#include <QString>

#include <map>
#include <memory>

namespace mirantepages {

// One read of one plugin, never changed after it is made. Shared between the
// library, the scheme handler and the pages that loaded it. See
// docs/research/plugin-system.md#pluginsnapshot.
struct PluginSnapshot {
    enum class Source { Installed, Debugging };
    Source source = Source::Installed;
    QString path;                          // the installed file or the debugging folder
    QByteArray bytes;                      // the archive as read; empty for a folder. install() writes it.
    QString error;                         // for people; empty when read and checked without error
    PluginManifest manifest;               // valid only when error is empty
    std::map<QString, QByteArray> files;   // unpacked content by entry name, folders excluded
    QByteArray iconData;                   // the manifest icon's bytes, or empty; the UI decodes it
};

using PluginSnapshotPtr = std::shared_ptr<const PluginSnapshot>;

} // namespace mirantepages
