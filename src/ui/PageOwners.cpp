#include "ui/PageOwners.h"

#include "kinds/ItemView.h"

#include <utility>

namespace mirantepages {

PageOwners::PageOwners(QObject *parent) : QObject(parent) {}

PageOwners::~PageOwners()
{
    const auto released = std::exchange(m_released, {});
    for (const QPointer<ItemView> &view : released)
        delete view.data();
}

void PageOwners::hold(const QString &itemId, PageHolder *holder)
{
    if (!itemId.isEmpty() && holder)
        m_holders.insert(itemId, holder);
}

void PageOwners::drop(const QString &itemId, PageHolder *holder)
{
    if (m_holders.value(itemId) == holder)
        m_holders.remove(itemId);
}

void PageOwners::dropAll(PageHolder *holder)
{
    for (auto it = m_holders.begin(); it != m_holders.end();) {
        if (it.value() == holder)
            it = m_holders.erase(it);
        else
            ++it;
    }
}

void PageOwners::release(const QString &itemId, PageHolder *holder, ItemView *view)
{
    if (!view)
        return;
    // Another view took over the item meanwhile, as a focus tab group that
    // adopted a kept temporary tab: this view is a second page, not needed.
    const PageHolder *current = m_holders.value(itemId, holder);
    if (current != holder) {
        view->deleteLater();
        return;
    }
    m_holders.remove(itemId);
    // A view released earlier for the item and not taken is not needed now.
    if (const QPointer<ItemView> older = m_released.take(itemId); older && older != view)
        older->deleteLater();
    m_released.insert(itemId, view);
    if (!m_sweepQueued) {
        m_sweepQueued = true;
        QMetaObject::invokeMethod(this, [this] { sweep(); }, Qt::QueuedConnection);
    }
}

ItemView *PageOwners::take(const QString &itemId, PageHolder *by)
{
    if (m_released.contains(itemId)) {
        if (ItemView *view = m_released.take(itemId))
            return view;
    }
    PageHolder *holder = m_holders.value(itemId);
    if (!holder || holder == by)
        return nullptr;
    // A holder that keeps its view stays its holder.
    ItemView *view = holder->releaseView(itemId, by);
    if (view && m_holders.value(itemId) == holder)
        m_holders.remove(itemId);
    return view;
}

PageHolder *PageOwners::holderOf(const QString &itemId) const { return m_holders.value(itemId); }

bool PageOwners::hasReleased(const QString &itemId) const { return m_released.value(itemId); }

// A view's destructor may save into the model, whose signals make views
// sync and call take(): the list is emptied first.
void PageOwners::sweep()
{
    m_sweepQueued = false;
    const auto released = std::exchange(m_released, {});
    for (const QPointer<ItemView> &view : released)
        delete view.data();
}

} // namespace mirantepages
