#include "web/IconCache.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QPixmap>
#include <QSaveFile>
#include <QSet>
#include <QtDebug>

namespace mirantepages {

namespace {

// The largest stored file: a 32 pixel tab icon on a 2x screen.
constexpr int kIconSize = 64;
// How long a new icon waits before it is written.
constexpr int kWriteDelayMs = 1000;
// The folders of the hosts' icons and of the pages' icons.
const QString kHosts = QStringLiteral("hosts/");
const QString kPages = QStringLiteral("pages/");

// Names that Windows keeps for devices, with any extension.
bool isReservedOnWindows(const QString &name)
{
    static const QSet<QString> reserved = {
        QStringLiteral("con"),  QStringLiteral("prn"),  QStringLiteral("aux"),  QStringLiteral("nul"),
        QStringLiteral("com1"), QStringLiteral("com2"), QStringLiteral("com3"), QStringLiteral("com4"),
        QStringLiteral("com5"), QStringLiteral("com6"), QStringLiteral("com7"), QStringLiteral("com8"),
        QStringLiteral("com9"), QStringLiteral("lpt1"), QStringLiteral("lpt2"), QStringLiteral("lpt3"),
        QStringLiteral("lpt4"), QStringLiteral("lpt5"), QStringLiteral("lpt6"), QStringLiteral("lpt7"),
        QStringLiteral("lpt8"), QStringLiteral("lpt9"),
    };
    return reserved.contains(name);
}

// The image to store: the icon's largest size, up to kIconSize, in device
// pixels.
QImage imageOf(const QIcon &icon)
{
    QSize size(kIconSize, kIconSize);
    QSize largest;
    for (const QSize &available : icon.availableSizes()) {
        if (available.width() * available.height() > largest.width() * largest.height())
            largest = available;
    }
    if (largest.isValid() && !largest.isEmpty())
        size = largest.boundedTo(size);
    return icon.pixmap(size, 1.0).toImage();
}

} // namespace

IconCache::IconCache(const QString &folder, QObject *parent)
    : QObject(parent), m_folder(folder)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(kWriteDelayMs);
    connect(&m_timer, &QTimer::timeout, this, &IconCache::flush);
}

IconCache::~IconCache() { flush(); }

QIcon IconCache::icon(const QUrl &page) const
{
    if (page.host().isEmpty())
        return {};
    const QIcon own = cached(kPages + pageFileName(page));
    return own.isNull() ? hostIcon(page.host()) : own;
}

QIcon IconCache::hostIcon(const QString &host) const
{
    if (host.isEmpty())
        return {};
    return cached(kHosts + fileName(host));
}

QIcon IconCache::cached(const QString &path) const
{
    const auto it = m_icons.constFind(path);
    if (it != m_icons.constEnd())
        return it.value();
    // A miss is kept too, as a null icon, so a page without an icon is not
    // looked for on disk at every paint. store() replaces it.
    QIcon icon;
    const QString file = QDir(m_folder).filePath(path);
    QPixmap pixmap;
    if (QFileInfo::exists(file) && pixmap.load(file, "PNG"))
        icon = QIcon(pixmap);
    m_icons.insert(path, icon);
    return icon;
}

void IconCache::store(const QUrl &page, const QIcon &icon)
{
    const QString host = page.host();
    if (host.isEmpty() || icon.isNull())
        return;
    const QImage image = imageOf(icon);
    if (image.isNull())
        return;
    // The host's icon is read before the page's is kept, which a host
    // without one would otherwise show.
    const bool hostHasIcon = !hostIcon(host).isNull();
    const QString path = page.path();
    const bool home = path.isEmpty() || path == QStringLiteral("/");
    bool changed = keep(kPages + pageFileName(page), icon, image);
    if (!hostHasIcon || home)
        changed = keep(kHosts + fileName(host), icon, image) || changed;
    if (changed)
        emit iconChanged(host.toLower());
}

bool IconCache::keep(const QString &path, const QIcon &icon, const QImage &image)
{
    const QIcon previous = cached(path);
    m_icons.insert(path, icon);
    const bool changed = previous.isNull() || imageOf(previous) != image;
    const auto written = m_written.constFind(path);
    if (written != m_written.constEnd() && written.value() == image) {
        m_waiting.remove(path);
        return changed;
    }
    m_waiting.insert(path, image);
    if (!m_timer.isActive())
        m_timer.start();
    return changed;
}

void IconCache::flush()
{
    m_timer.stop();
    if (m_waiting.isEmpty())
        return;
    const QDir folder(m_folder);
    folder.mkpath(kHosts);
    folder.mkpath(kPages);
    // A failed write only means the icon is not there at the next start.
    for (auto it = m_waiting.constBegin(); it != m_waiting.constEnd(); ++it) {
        QSaveFile file(folder.filePath(it.key()));
        if (file.open(QIODevice::WriteOnly) && it.value().save(&file, "PNG") && file.commit())
            m_written.insert(it.key(), it.value());
        else
            qWarning().noquote() << "Could not write the icon" << QDir::toNativeSeparators(file.fileName());
    }
    m_waiting.clear();
}

QString IconCache::fileName(const QString &host)
{
    QString name = host.toLower();
    for (QChar &c : name) {
        if (!c.isLetter() && !c.isDigit() && c != QLatin1Char('.') && c != QLatin1Char('-'))
            c = QLatin1Char('_');
    }
    if (isReservedOnWindows(name.section(QLatin1Char('.'), 0, 0)))
        name.prepend(QLatin1Char('_'));
    return name + QStringLiteral(".png");
}

QString IconCache::pageFileName(const QUrl &page)
{
    const QByteArray address = page.toEncoded(QUrl::RemoveScheme | QUrl::RemoveFragment | QUrl::RemoveUserInfo
                                              | QUrl::StripTrailingSlash);
    const QByteArray hash = QCryptographicHash::hash(address, QCryptographicHash::Sha1);
    return QString::fromLatin1(hash.toHex()) + QStringLiteral(".png");
}

} // namespace mirantepages
