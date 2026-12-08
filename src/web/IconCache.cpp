#include "web/IconCache.h"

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

QIcon IconCache::icon(const QString &host) const
{
    if (host.isEmpty())
        return {};
    const QString name = fileName(host);
    const auto it = m_icons.constFind(name);
    if (it != m_icons.constEnd())
        return it.value();
    // A miss is kept too, as a null icon, so a host without an icon is not
    // looked for on disk at every paint. store() replaces it.
    QIcon icon;
    const QString path = QDir(m_folder).filePath(name);
    QPixmap pixmap;
    if (QFileInfo::exists(path) && pixmap.load(path, "PNG"))
        icon = QIcon(pixmap);
    m_icons.insert(name, icon);
    return icon;
}

void IconCache::store(const QString &host, const QIcon &icon)
{
    if (host.isEmpty() || icon.isNull())
        return;
    const QString name = fileName(host);
    const QIcon previous = this->icon(host);
    m_icons.insert(name, icon);
    const QImage image = imageOf(icon);
    if (image.isNull())
        return;
    if (previous.isNull() || imageOf(previous) != image)
        emit iconChanged(host.toLower());
    const auto written = m_written.constFind(name);
    if (written != m_written.constEnd() && written.value() == image) {
        m_waiting.remove(name);
        return;
    }
    m_waiting.insert(name, image);
    if (!m_timer.isActive())
        m_timer.start();
}

void IconCache::flush()
{
    m_timer.stop();
    if (m_waiting.isEmpty())
        return;
    QDir().mkpath(m_folder);
    // A failed write only means the icon is not there at the next start.
    for (auto it = m_waiting.constBegin(); it != m_waiting.constEnd(); ++it) {
        QSaveFile file(QDir(m_folder).filePath(it.key()));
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

} // namespace mirantepages
