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

namespace mirantepages {

namespace {

const QString kFolder = QStringLiteral("icons");

} // namespace

ImageIcons::ImageIcons(QObject *parent) : QObject(parent) {}

ImageIcons::~ImageIcons() = default;

void ImageIcons::setWorkspace(const QString &dir)
{
    m_dir = dir.startsWith(QLatin1Char(':')) ? QString() : dir;
    m_icons.clear();
    delete m_watcher;
    m_watcher = nullptr;
    if (m_dir.isEmpty())
        return;
    m_watcher = new QFileSystemWatcher(this);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, &ImageIcons::onFolderChanged);
    watch();
}

bool ImageIcons::canImport() const { return !m_dir.isEmpty(); }

// Watches the workspace folder until icons/ exists, so its making is seen,
// and then icons/ too.
void ImageIcons::watch()
{
    if (!m_watcher)
        return;
    if (!m_watcher->directories().contains(m_dir))
        m_watcher->addPath(m_dir);
    const QString folder = QDir(m_dir).filePath(kFolder);
    if (QFileInfo(folder).isDir() && !m_watcher->directories().contains(folder))
        m_watcher->addPath(folder);
}

void ImageIcons::onFolderChanged()
{
    watch();
    // Files are never changed, so only those that were missing may change.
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
    QIcon icon;
    QImageReader reader(path);
    if (QFileInfo(path).isFile() && reader.canRead())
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

} // namespace mirantepages
