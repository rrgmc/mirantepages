#pragma once

#include <QHash>
#include <QIcon>
#include <QObject>
#include <QString>
#include <QStringList>

class QFileSystemWatcher;
class QTimer;

namespace mirantepages {

// The image files chosen as icons, in the workspace's icons/ folder. Each is
// named by a hash of its content, so it is written once and never changed.
// The folder is watched, so a file that arrives through the sync tool shows
// when it arrives. See docs/data-model.md#icons.
class ImageIcons : public QObject {
    Q_OBJECT
public:
    static constexpr qint64 maxFileSize = 1024 * 1024;

    explicit ImageIcons(QObject *parent = nullptr);
    ~ImageIcons() override;

    // The workspace folder; empty, or the sample (":…"), for none. Forgets
    // the icons read before, and emits changed() when the folder changes.
    void setWorkspace(const QString &dir);
    // Whether import() may write: a workspace that is not the sample.
    bool canImport() const;

    // The icon of a file of icons/, such as "3f2a….png". A null icon when
    // the name is not one import() makes, or the file is missing, larger
    // than maxFileSize, or not an image Qt can read.
    QIcon icon(const QString &fileName) const;

    // Copies the image at path into icons/, unless a file of that name is
    // there already, and returns its name. Empty, with the reason in error,
    // when it cannot import, the file cannot be read, is larger than
    // maxFileSize, is not an image Qt reads, or cannot be written.
    QString import(const QString &path, QString *error = nullptr);

    // The name import() gives content in the image format: the first 32
    // hexadecimal digits of its SHA-256 hash, ".", and the format in lower
    // case, such as "png" or "svg".
    static QString nameFor(const QByteArray &content, const QString &format);
    // Whether name has that form, so it names no other file.
    static bool isValidName(const QString &name);
    // The image formats the icon chooser offers, as file suffixes. SVG and
    // WebP need Qt's qtsvg and qtimageformats, which the Qt setup installs:
    // without them such files read as null images, with no error.
    static QStringList fileFormats();

signals:
    // The workspace changed, or a file that was missing may have arrived.
    void changed();

private:
    void watch();
    void onFolderChanged();
    void retryMissing();

    QString m_dir;
    QFileSystemWatcher *m_watcher = nullptr;
    QTimer *m_retry = nullptr;
    // By name; a null icon for a file that was missing or unreadable.
    mutable QHash<QString, QIcon> m_icons;
};

} // namespace mirantepages
