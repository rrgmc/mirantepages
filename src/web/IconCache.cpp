#include "web/IconCache.h"

#include <QDir>
#include <QFileInfo>
#include <QPixmap>

namespace mirantepages {

namespace {

// The size of the stored files.
constexpr int kIconSize = 32;

} // namespace

IconCache::IconCache(const QString &folder)
    : m_folder(folder)
{
}

QIcon IconCache::icon(const QString &host) const
{
    if (host.isEmpty())
        return {};
    const QString name = fileName(host);
    const auto it = m_icons.constFind(name);
    if (it != m_icons.constEnd())
        return it.value();
    const QString path = QDir(m_folder).filePath(name);
    if (!QFileInfo::exists(path))
        return {};
    QPixmap pixmap;
    if (!pixmap.load(path, "PNG"))
        return {};
    QIcon icon(pixmap);
    m_icons.insert(name, icon);
    return icon;
}

void IconCache::store(const QString &host, const QIcon &icon)
{
    if (host.isEmpty() || icon.isNull())
        return;
    const QString name = fileName(host);
    m_icons.insert(name, icon);
    const QPixmap pixmap = icon.pixmap(QSize(kIconSize, kIconSize));
    if (pixmap.isNull())
        return;
    QDir().mkpath(m_folder);
    // A failed write only means the icon is not there at the next start.
    pixmap.save(QDir(m_folder).filePath(name), "PNG");
}

QString IconCache::fileName(const QString &host)
{
    QString name = host.toLower();
    for (QChar &c : name) {
        if (!c.isLetter() && !c.isDigit() && c != QLatin1Char('.') && c != QLatin1Char('-'))
            c = QLatin1Char('_');
    }
    return name + QStringLiteral(".png");
}

} // namespace mirantepages
