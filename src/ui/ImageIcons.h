#pragma once

#include <QHash>
#include <QIcon>
#include <QObject>
#include <QString>

class QFileSystemWatcher;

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
    // the icons read before.
    void setWorkspace(const QString &dir);
    // Whether import() may write: a workspace that is not the sample.
    bool canImport() const;

    // The icon of a file of icons/, such as "3f2a….png". A null icon when
    // the name is not one import() makes, or the file is missing or cannot
    // be read.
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

signals:
    // A file that was missing may have arrived.
    void changed();

private:
    void watch();
    void onFolderChanged();

    QString m_dir;
    QFileSystemWatcher *m_watcher = nullptr;
    // By name; a null icon for a file that was missing or unreadable.
    mutable QHash<QString, QIcon> m_icons;
};

} // namespace mirantepages
