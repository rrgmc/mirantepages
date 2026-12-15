#include "ui/TabHistory.h"

namespace mirantepages {

namespace {

bool same(const OpenTabsState &a, const OpenTabsState &b)
{
    return a.current == b.current && a.currentItem == b.currentItem;
}

} // namespace

TabHistory::TabHistory(QObject *parent) : QObject(parent) {}

void TabHistory::visit(const OpenTabsState &shown)
{
    if (shown.current.isEmpty())
        return;
    if (m_current >= 0 && same(m_entries[std::size_t(m_current)], shown))
        return;
    m_entries.erase(m_entries.begin() + (m_current + 1), m_entries.end());
    m_entries.push_back(shown);
    if (int(m_entries.size()) > maxEntries)
        m_entries.erase(m_entries.begin(), m_entries.begin() + (int(m_entries.size()) - maxEntries));
    m_current = int(m_entries.size()) - 1;
    emit changed();
}

void TabHistory::replaceCurrent(const OpenTabsState &shown)
{
    if (m_current < 0 || shown.current.isEmpty() || same(m_entries[std::size_t(m_current)], shown))
        return;
    m_entries[std::size_t(m_current)] = shown;
    // The entry before or after may now be the same as this one.
    if (m_current + 1 < int(m_entries.size()) && same(m_entries[std::size_t(m_current + 1)], shown))
        m_entries.erase(m_entries.begin() + (m_current + 1));
    if (m_current > 0 && same(m_entries[std::size_t(m_current - 1)], shown)) {
        m_entries.erase(m_entries.begin() + (m_current - 1));
        --m_current;
    }
    emit changed();
}

void TabHistory::clear()
{
    if (m_entries.empty())
        return;
    m_entries.clear();
    m_current = -1;
    emit changed();
}

bool TabHistory::canGoBack() const { return m_current > 0; }

bool TabHistory::canGoForward() const { return m_current >= 0 && m_current + 1 < int(m_entries.size()); }

std::optional<OpenTabsState> TabHistory::back(const std::function<bool(const OpenTabsState &)> &canShow)
{
    return move(-1, canShow);
}

std::optional<OpenTabsState> TabHistory::forward(const std::function<bool(const OpenTabsState &)> &canShow)
{
    return move(1, canShow);
}

std::optional<OpenTabsState> TabHistory::move(int step, const std::function<bool(const OpenTabsState &)> &canShow)
{
    if (m_current < 0)
        return std::nullopt;
    bool dropped = false;
    int index = m_current + step;
    while (index >= 0 && index < int(m_entries.size())) {
        if (canShow(m_entries[std::size_t(index)]))
            break;
        // What it showed is gone: drop it, and look at the next one.
        m_entries.erase(m_entries.begin() + index);
        dropped = true;
        if (step < 0) {
            --m_current;
            --index;
        }
    }
    std::optional<OpenTabsState> found;
    if (index >= 0 && index < int(m_entries.size())) {
        m_current = index;
        found = m_entries[std::size_t(index)];
    }
    if (found || dropped)
        emit changed();
    return found;
}

} // namespace mirantepages
