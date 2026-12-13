#pragma once

#include "web/DownloadList.h"

#include <QWidget>

#include <functional>
#include <memory>

class QLineEdit;
class QPushButton;

namespace mirantepages {

// The Downloads window: every download of the app, newest first under a
// heading per day, as Chrome's downloads page shows them. Each row has the
// file's icon, its name, its address, its state and its buttons. A search
// field filters by name and address. See docs/ui.md#downloads and decision
// 0092.
class DownloadsWindow : public QWidget {
    Q_OBJECT
public:
    // What the window asks the system to do. Tests replace them.
    struct Actions {
        std::function<void(const QString &path)> openFile;
        std::function<void(const QString &path)> showInFolder;
        std::function<void(const QString &folder)> openFolder;
    };

    explicit DownloadsWindow(DownloadList &list, QWidget *parent = nullptr);
    ~DownloadsWindow() override;

    void setActions(Actions actions);
    // The folder Open Downloads Folder opens; without it, the system's
    // download folder.
    void setFolderSource(std::function<QString()> folder);

    // The line under a download's name, such as "1.2 MB/s, 3.4 MB of 10 MB,
    // 5 seconds left", "Cancelled" or "Deleted". Empty for a finished
    // download whose file is still there. Pure, for tests.
    static QString statusText(const DownloadList::Entry &entry, bool fileExists);

    // For tests.
    QLineEdit *searchField() const;
    QPushButton *clearAllButton() const;
    QList<int> shownIds() const;          // in their order
    QWidget *rowOf(int id) const;         // null when not shown
    QStringList headings() const;         // the day headings, in their order

protected:
    void showEvent(QShowEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
