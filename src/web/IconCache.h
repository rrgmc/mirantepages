#pragma once

#include <QHash>
#include <QIcon>
#include <QImage>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>

namespace mirantepages {

// The pages' own icons (favicons), cached on this computer in a folder of
// the app's local data, so a tab shows its page's icon before the page
// loads. Never synced. See docs/item-kinds.md#title-and-icon.
//
// Each page keeps its own icon, by its address, because a site may show a
// page's state in its icon, as GitHub does with a repository's CI result
// (decision 0090). Each host keeps one more, for its pages that never loaded
// on this computer: the icon of its first page, replaced only by its home
// page's.
class IconCache : public QObject {
    Q_OBJECT
public:
    // main.cpp passes <app local data>/page-icons; tests a temporary folder.
    // The folder is made when the first icon is written.
    explicit IconCache(const QString &folder, QObject *parent = nullptr);
    // Writes the icons still waiting.
    ~IconCache() override;

    // The icon of a page: its own, else its host's. A null icon if none is
    // cached or the address has no host.
    QIcon icon(const QUrl &page) const;
    // The icon of a host alone; null if none is cached.
    QIcon hostIcon(const QString &host) const;
    // Keeps the icon of a page in memory and writes it as a PNG file of up
    // to 64 by 64 pixels, enough for a tab icon on a 2x screen. The host
    // takes it too if it has no icon yet, or if the page is its home page
    // (the path empty or "/"). The write waits a moment, so a page that
    // sets its icon several times is written once, and an icon equal to the
    // one written before is not written again. A null icon or an address
    // without a host is ignored.
    void store(const QUrl &page, const QIcon &icon);
    // Writes the icons still waiting now.
    void flush();

    // The file of a host's icon, under "hosts/": the host in lower case,
    // with any character other than letters, digits, "." and "-" replaced
    // by "_", and ".png". A name that Windows keeps for a device, such as
    // "con" or "nul", before its first ".", gets "_" in front.
    static QString fileName(const QString &host);
    // The file of a page's icon, under "pages/": the SHA-1 of the address
    // without its scheme, user, fragment and trailing "/", in hex, and
    // ".png", so http and https, and "a" and "a/", share one.
    static QString pageFileName(const QUrl &page);

signals:
    // store() changed the icon of a page of a host, or the host's own, in
    // lower case: a new icon, or an image that differs from the one held
    // before.
    void iconChanged(const QString &host);

private:
    // Each by its path in the folder, such as "hosts/example.com.png".
    QIcon cached(const QString &path) const;
    // Keeps the image of a path and schedules its write; true if it
    // differs from the one held before.
    bool keep(const QString &path, const QIcon &icon, const QImage &image);

    QString m_folder;
    mutable QHash<QString, QIcon> m_icons;
    // By path: the images written, and those waiting to be written.
    QHash<QString, QImage> m_written;
    QHash<QString, QImage> m_waiting;
    QTimer m_timer;
};

} // namespace mirantepages
