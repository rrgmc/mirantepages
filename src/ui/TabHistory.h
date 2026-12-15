#pragma once

#include "core/DeviceSettings.h"

#include <QObject>

#include <functional>
#include <optional>
#include <vector>

namespace mirantepages {

// What the page area showed, in order, for Back and Forward: each entry is a
// view and its current item, as OpenTabsState keeps them. It lives only in
// this run of the app and for the open workspace. See
// docs/ui.md#back-and-forward and decision 0097.
class TabHistory : public QObject {
    Q_OBJECT
public:
    // How many entries are kept; the oldest go first.
    static constexpr int maxEntries = 100;

    explicit TabHistory(QObject *parent = nullptr);

    // Adds what is shown now after the current entry, dropping the entries
    // after it. Nothing for an empty state, or for the current entry again.
    void visit(const OpenTabsState &shown);
    // Puts what a move shows in place of the current entry, such as a tab
    // group whose item was removed and that shows another.
    void replaceCurrent(const OpenTabsState &shown);
    void clear();

    bool canGoBack() const;
    bool canGoForward() const;
    // Moves to the nearest entry before, or after, the current one that
    // canShow accepts, and returns it; the entries skipped on the way are
    // dropped, since what they showed is gone. Nothing when there is none,
    // and then the current entry stays.
    std::optional<OpenTabsState> back(const std::function<bool(const OpenTabsState &)> &canShow);
    std::optional<OpenTabsState> forward(const std::function<bool(const OpenTabsState &)> &canShow);

    // For tests.
    const std::vector<OpenTabsState> &entries() const { return m_entries; }
    int currentIndex() const { return m_current; }

signals:
    void changed();

private:
    std::optional<OpenTabsState> move(int step, const std::function<bool(const OpenTabsState &)> &canShow);

    std::vector<OpenTabsState> m_entries;
    int m_current = -1;
};

} // namespace mirantepages
