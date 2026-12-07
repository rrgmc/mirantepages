#pragma once

#include <QList>
#include <QObject>

#include <functional>
#include <memory>

namespace mirantepages {

class ItemView;

// Staged loading of an opened tab group's pages: loads views in the order
// given, at most atOnce at a time, starting the next when one reports
// loadFinished(). Views already loaded, light views and views deleted
// meanwhile are skipped. Loading stops for good once full() says so, such as
// when the view pool's hidden pages reach its limit. See decision 0021 and
// docs/ui.md#open-tab-groups.
class TabLoader : public QObject {
    Q_OBJECT
public:
    explicit TabLoader(QObject *parent = nullptr);
    ~TabLoader() override;
    void setAtOnce(int pages);   // 3 by default; at least 1
    // How long a load may hold its slot without reporting loadFinished():
    // 30 seconds by default. Tests shorten it.
    void setTimeLimit(int ms);
    void setFull(std::function<bool()> full);
    // Replaces any loading still going on with these views.
    void start(const QList<ItemView *> &views);
    void stop();
    bool isRunning() const;
signals:
    void finished();   // every view loaded, or stopped by full()
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
