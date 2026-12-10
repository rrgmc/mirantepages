#include "plugins/PluginRules.h"

#include "plugins/PluginArchive.h"
#include "plugins/PluginManifest.h"

#include <QCoreApplication>
#include <QSet>
#include <QStringDecoder>

namespace mirantepages::plugins::detail {

namespace {

const QString kManifestName = QStringLiteral("manifest.json");

} // namespace

QString tr(const char *text) { return QCoreApplication::translate("Plugins", text); }

EntryName checkEntryName(const QByteArray &raw)
{
    EntryName result;
    QStringDecoder decoder(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    result.name = decoder.decode(raw);
    if (decoder.hasError()) {
        result.error = tr("An entry's name is not UTF-8.");
        return result;
    }

    const QString notAllowed = tr("The entry name %1 is not allowed.").arg(result.name);
    if (raw.isEmpty() || raw.size() > kMaxNameBytes || raw.startsWith('/')) {
        result.error = notAllowed;
        return result;
    }
    for (const char c : raw) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte < 0x20 || byte == 0x7f || c == '\\' || c == ':') {
            result.error = notAllowed;
            return result;
        }
    }

    result.folder = result.name.endsWith(u'/');
    const QString path = result.folder ? result.name.chopped(1) : result.name;
    const QStringList segments = path.split(u'/');
    for (const QString &segment : segments) {
        if (segment.isEmpty() || segment == QLatin1String(".") || segment == QLatin1String("..")) {
            result.error = notAllowed;
            return result;
        }
    }
    if (segments.first() == QLatin1String("_mirante"))
        result.error = tr("The entry %1 is under _mirante/, which is kept for the app.").arg(result.name);
    return result;
}

QString tooManyEntries() { return tr("The plugin has more than 2,000 entries."); }

QString entryTooLarge(const QString &name) { return tr("The entry %1 is larger than 20 MB unpacked.").arg(name); }

QString totalTooLarge() { return tr("The plugin's entries are larger than 100 MB unpacked in all."); }

void finishSnapshot(PluginSnapshot &snapshot, const QStringList &names, const PluginVersion &appVersion,
                    bool inArchive)
{
    const auto manifestFile = snapshot.files.find(kManifestName);
    if (manifestFile == snapshot.files.end()) {
        // Every entry inside one folder that holds the manifest: the folder
        // was zipped instead of its contents.
        QString top;
        bool oneFolder = !names.isEmpty();
        for (const QString &name : names) {
            const qsizetype slash = name.indexOf(u'/');
            if (slash < 0) {
                oneFolder = false;
                break;
            }
            const QString first = name.left(slash);
            if (top.isEmpty())
                top = first;
            else if (first != top) {
                oneFolder = false;
                break;
            }
        }
        if (oneFolder && snapshot.files.count(top + u'/' + kManifestName) > 0)
            snapshot.error = inArchive
                                 ? tr("The files are inside a folder; zip the folder's contents instead.")
                                 : tr("The files are inside a folder; choose that folder instead.");
        else
            snapshot.error = tr("There is no manifest.json at the top of the plugin.");
        return;
    }

    QSet<QString> fileNames;
    for (const auto &[name, content] : snapshot.files)
        fileNames.insert(name);
    ManifestResult parsed = parseManifest(manifestFile->second, fileNames, appVersion);
    if (!parsed.manifest) {
        snapshot.error = parsed.error;
        return;
    }
    snapshot.manifest = std::move(*parsed.manifest);

    if (!snapshot.manifest.icon.isEmpty()) {
        const QByteArray &icon = snapshot.files.at(snapshot.manifest.icon);
        if (icon.size() > kMaxIconBytes) {
            snapshot.error = tr("The icon %1 is larger than 256 KB.").arg(snapshot.manifest.icon);
            return;
        }
        snapshot.iconData = icon;
    }
}

} // namespace mirantepages::plugins::detail
