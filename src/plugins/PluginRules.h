#pragma once

#include "plugins/PluginSnapshot.h"
#include "plugins/PluginVersion.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

// The rules that readArchive() and readFolder() share. Private to
// mp_plugins. See docs/research/plugin-system.md#archive-rules.
namespace mirantepages::plugins::detail {

// QCoreApplication::translate("Plugins", text): this library has no QObject
// of its own for tr().
QString tr(const char *text);

struct EntryName {
    QString error;   // for people; empty when the name is allowed
    QString name;    // decoded, as stored: a folder ends in "/"
    bool folder = false;
};

// Checks an entry's name, as its raw bytes, by the archive rules: UTF-8,
// relative, "/" between segments, no "..", "." or empty segment, no "\", no
// ":", no control character, at most 512 bytes, and nothing under
// "_mirante/".
EntryName checkEntryName(const QByteArray &raw);

// The limit errors, with the same wording for archives and folders.
QString tooManyEntries();
QString entryTooLarge(const QString &name);
QString totalTooLarge();

// Once every file is read into snapshot.files: finds manifest.json at the
// top, parses it, and keeps the icon's bytes. names: every entry, folders
// ending in "/". inArchive picks the "inside a folder" advice. Sets
// snapshot.error on the first rule broken.
void finishSnapshot(PluginSnapshot &snapshot, const QStringList &names, const PluginVersion &appVersion,
                    bool inArchive);

} // namespace mirantepages::plugins::detail
