// Adapted from mirante-core src/items/ViewPool.h.
#pragma once

#include <QObject>

#include <functional>
#include <memory>

namespace mirantepages {

// Applies the memory policy of docs/web-views.md#memory-policy. Tabs with
// pages report when they are shown and hidden. When more hidden pages are
// loaded than the limit allows, those hidden longest are unloaded.
class ViewPool : public QObject {
    Q_OBJECT
public:
    explicit ViewPool(QObject *parent = nullptr);
    ~ViewPool() override;

    // The number of hidden pages kept loaded. 12 by default.
    void setLimit(int hiddenViews);
    int limit() const;

    // Adds a view whose page is loaded, as visible. unload is called when
    // the pool unloads it; the pool then forgets it, and the view is added
    // again when it loads again. Adding a view already there changes nothing.
    void add(QObject *view, std::function<void()> unload);
    void remove(QObject *view);
    void setVisible(QObject *view, bool visible);
    bool contains(QObject *view) const;

    // Loaded views that are hidden.
    int hiddenCount() const;
    // Whether the hidden loaded views reach the limit: staged loading stops.
    bool isFull() const;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
