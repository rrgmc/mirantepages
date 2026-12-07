#pragma once

#include <QHash>
#include <QIcon>
#include <QString>

namespace mirantepages {

// The pages' own icons (favicons), cached on this computer by host name, in
// a folder of the app's local data, so a tab shows its page's icon before
// the page loads. Never synced. See docs/item-kinds.md#title-and-icon.
class IconCache {
public:
    // main.cpp passes <app local data>/icons; tests a temporary folder. The
    // folder is made when the first icon is stored.
    explicit IconCache(const QString &folder);
    // The icon of a host: from memory, else from its file. A null icon if
    // none is cached or the host is empty.
    QIcon icon(const QString &host) const;
    // Keeps the icon in memory and writes it as a PNG file, 32 by 32. A null
    // icon or an empty host is ignored.
    void store(const QString &host, const QIcon &icon);
    // The file name of a host's icon: the host in lower case, with any
    // character other than letters, digits, "." and "-" replaced by "_",
    // and ".png".
    static QString fileName(const QString &host);
private:
    QString m_folder;
    mutable QHash<QString, QIcon> m_icons;
};

} // namespace mirantepages
