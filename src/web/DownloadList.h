#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

#include <memory>
#include <optional>

class QWebEngineDownloadRequest;

namespace mirantepages {

// Every download of the app, from every profile and window, newest first, as
// the Downloads window shows them. ProfileManager hands it each download it
// accepts. The finished ones are kept in a JSON file on this computer, up to
// kMaxKept. See docs/web-views.md#downloads and decision 0092.
class DownloadList : public QObject {
    Q_OBJECT
public:
    enum class State { InProgress, Paused, Completed, Cancelled, Failed };

    struct Entry {
        int id = 0;
        QUrl url;            // where the file came from
        QString path;        // the full path of the file
        QDateTime started;   // local time
        State state = State::InProgress;
        qint64 received = 0;
        qint64 total = -1;   // -1 when the server did not say
        QString failure;     // why it failed, from Qt WebEngine
        qint64 bytesPerSecond = 0;   // while in progress; 0 until measured
    };

    static constexpr int kMaxKept = 200;

    // file keeps the list between runs; empty keeps nothing.
    explicit DownloadList(const QString &file = {}, QObject *parent = nullptr);
    ~DownloadList() override;

    // Follows a download that was accepted. The list does not own it: its
    // profile does.
    void add(QWebEngineDownloadRequest *request);

    QList<Entry> entries() const;   // newest first
    std::optional<Entry> entry(int id) const;
    // Downloads in progress or paused.
    int activeCount() const;
    // Whether this run added a download.
    bool hasSessionDownloads() const;
    // What share of the active downloads' bytes arrived, from 0 to 1; -1
    // when none is active or none knows its size.
    double activeProgress() const;

    // A paused download, or a failed one of this run, can go on.
    bool canResume(int id) const;
    void pause(int id);
    void resume(int id);
    void cancel(int id);
    // Takes it off the list, cancelling it first if it runs. The file stays.
    void remove(int id);
    // Takes every download that does not run off the list.
    void clear();

signals:
    void added(int id);
    void changed(int id);
    void removed(int id);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
