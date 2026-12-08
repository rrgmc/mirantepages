#pragma once

#include <QHash>
#include <QIcon>
#include <QImage>
#include <QObject>
#include <QString>
#include <QTimer>

namespace mirantepages {

// The pages' own icons (favicons), cached on this computer by host name, in
// a folder of the app's local data, so a tab shows its page's icon before
// the page loads. Never synced. See docs/item-kinds.md#title-and-icon.
class IconCache : public QObject {
    Q_OBJECT
public:
    // main.cpp passes <app local data>/icons; tests a temporary folder. The
    // folder is made when the first icon is written.
    explicit IconCache(const QString &folder, QObject *parent = nullptr);
    // Writes the icons still waiting.
    ~IconCache() override;

    // The icon of a host: from memory, else from its file. A null icon if
    // none is cached or the host is empty.
    QIcon icon(const QString &host) const;
    // Keeps the icon in memory and writes it as a PNG file of up to 64 by
    // 64 pixels, enough for a tab icon on a 2x screen. The write waits a
    // moment, so a page that sets its icon several times is written once,
    // and an icon equal to the one written before is not written again. A
    // null icon or an empty host is ignored.
    void store(const QString &host, const QIcon &icon);
    // Writes the icons still waiting now.
    void flush();

    // The file name of a host's icon: the host in lower case, with any
    // character other than letters, digits, "." and "-" replaced by "_",
    // and ".png". A name that Windows keeps for a device, such as "con" or
    // "nul", before its first ".", gets "_" in front.
    static QString fileName(const QString &host);

signals:
    // store() changed the icon of a host, in lower case: a new host, or an
    // image that differs from the one held before.
    void iconChanged(const QString &host);

private:
    QString m_folder;
    mutable QHash<QString, QIcon> m_icons;
    // By file name: the images written, and those waiting to be written.
    QHash<QString, QImage> m_written;
    QHash<QString, QImage> m_waiting;
    QTimer m_timer;
};

} // namespace mirantepages
