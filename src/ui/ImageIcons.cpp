#include "ui/ImageIcons.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QImageReader>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTimer>

namespace mirantepages {

namespace {

const QString kFolder = QStringLiteral("icons");

} // namespace

ImageIcons::ImageIcons(QObject *parent) : QObject(parent), m_retry(new QTimer(this))
{
    // A sync tool may make a file and write it in a second step, so a file
    // still unreadable at the folder's change is tried again a little later.
    m_retry->setSingleShot(true);
    m_retry->setInterval(1000);
    connect(m_retry, &QTimer::timeout, this, &ImageIcons::retryMissing);
}

ImageIcons::~ImageIcons() = default;

void ImageIcons::setWorkspace(const QString &dir)
{
    const QString folder = dir.startsWith(QLatin1Char(':')) ? QString() : dir;
    const bool changedFolder = folder != m_dir;
    m_dir = folder;
    m_icons.clear();
    m_retry->stop();
    delete m_watcher;
    m_watcher = nullptr;
    if (!m_dir.isEmpty()) {
        m_watcher = new QFileSystemWatcher(this);
        connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, &ImageIcons::onFolderChanged);
        watch();
    }
    if (changedFolder)
        emit changed();
}

bool ImageIcons::canImport() const { return !m_dir.isEmpty(); }

// Watches icons/ once it exists, else the workspace folder, to see it made.
void ImageIcons::watch()
{
    if (!m_watcher)
        return;
    const QString folder = QDir(m_dir).filePath(kFolder);
    const QStringList watched = m_watcher->directories();
    if (QFileInfo(folder).isDir()) {
        if (!watched.contains(folder))
            m_watcher->addPath(folder);
        if (watched.contains(m_dir))
            m_watcher->removePath(m_dir);
    } else {
        if (watched.contains(folder))
            m_watcher->removePath(folder);
        if (!watched.contains(m_dir))
            m_watcher->addPath(m_dir);
    }
}

void ImageIcons::onFolderChanged()
{
    watch();
    retryMissing();
    m_retry->start();
}

// Files are never changed, so only those that were missing may change.
void ImageIcons::retryMissing()
{
    bool missing = false;
    for (auto it = m_icons.begin(); it != m_icons.end();) {
        if (it.value().isNull()) {
            it = m_icons.erase(it);
            missing = true;
        } else {
            ++it;
        }
    }
    if (missing)
        emit changed();
}

QIcon ImageIcons::icon(const QString &fileName) const
{
    if (m_dir.isEmpty() || !isValidName(fileName))
        return {};
    const auto it = m_icons.constFind(fileName);
    if (it != m_icons.constEnd())
        return it.value();
    const QString path = QDir(m_dir).filePath(kFolder + QLatin1Char('/') + fileName);
    // Read once whole, so a broken file, an SVG included, counts as missing.
    QIcon icon;
    const QFileInfo info(path);
    if (info.isFile() && info.size() <= maxFileSize && !QImageReader(path).read().isNull())
        icon = QIcon(path);
    m_icons.insert(fileName, icon);
    return icon;
}

QString ImageIcons::import(const QString &path, QString *error)
{
    const auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return QString();
    };
    if (!canImport())
        return fail(tr("This workspace cannot keep image files."));
    QFile file(path);
    if (file.size() > maxFileSize)
        return fail(tr("The image is larger than 1 MB."));
    if (!file.open(QIODevice::ReadOnly))
        return fail(tr("The file could not be read: %1").arg(file.errorString()));
    const QByteArray content = file.read(maxFileSize + 1);
    if (content.size() > maxFileSize)
        return fail(tr("The image is larger than 1 MB."));

    QBuffer buffer;
    buffer.setData(content);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    const QString format = QString::fromLatin1(reader.format()).toLower();
    if (format.isEmpty() || !reader.canRead() || reader.read().isNull())
        return fail(tr("The file is not an image that Mirante Pages can read."));

    const QString name = nameFor(content, format);
    const QDir folder(QDir(m_dir).filePath(kFolder));
    const QString target = folder.filePath(name);
    if (!QFileInfo(target).isFile()) {
        if (!QDir().mkpath(folder.path()))
            return fail(tr("The folder %1 could not be made.").arg(QDir::toNativeSeparators(folder.path())));
        QSaveFile out(target);
        if (!out.open(QIODevice::WriteOnly) || out.write(content) != content.size() || !out.commit())
            return fail(tr("The image could not be written: %1").arg(out.errorString()));
    }
    m_icons.remove(name);
    watch();
    return name;
}

QString ImageIcons::nameFor(const QByteArray &content, const QString &format)
{
    const QByteArray hash = QCryptographicHash::hash(content, QCryptographicHash::Sha256).toHex().left(32);
    return QString::fromLatin1(hash) + QLatin1Char('.') + format.toLower();
}

bool ImageIcons::isValidName(const QString &name)
{
    static const QRegularExpression pattern(QStringLiteral("^[0-9a-f]{32}\\.[a-z0-9]{1,8}$"));
    return pattern.match(name).hasMatch();
}

QStringList ImageIcons::fileFormats()
{
    return {QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("gif"),
            QStringLiteral("bmp"), QStringLiteral("svg"), QStringLiteral("ico"), QStringLiteral("webp")};
}

} // namespace mirantepages
