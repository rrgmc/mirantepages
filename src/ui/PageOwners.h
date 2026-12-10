#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QString>

namespace mirantepages {

class ItemView;

// What PageOwners asks of a tab group view that holds item pages.
// TabGroupView implements it.
class PageHolder {
public:
    virtual ~PageHolder() = default;
    // Takes the item's view out of the holder's stack and out of the view
    // pool, and returns it without deleting it, hidden and without a parent,
    // for the holder taker. A tab group's tab then shows its placeholder; a
    // focus tab group drops the tab. nullptr if the holder has no view for
    // the item, or keeps it: a tab group gives it up only to the focus tab
    // group that shows the item, or, when its tab group no longer holds the
    // item, to the item's new home.
    virtual ItemView *releaseView(const QString &itemId, const PageHolder *taker) = 0;
};

// Hands an item's page from one tab group view to another, so it moves
// without a reload: its history, scroll position and form state stay. See
// docs/ui.md#focus and decision 0056.
//
// An item has at most one page. Its owner is the view of the focus tab group
// of its visible reference, if there is one, else the view of its home tab
// group (docs/plans/m6-focus.md). When a reference is added or removed, both
// views hear the model's signals, in an order that is not known. The handoff
// works in either order:
//
// - The view that now needs the page syncs first. It calls take(), which
//   asks the holder for the view with PageHolder::releaseView(), and puts it
//   in its own stack. When the old holder syncs later, the tab has no view
//   to give up any more.
// - The view that loses the page syncs first. It calls release() with the
//   view, which waits here, out of every stack. When the new owner syncs, in
//   the same turn of the event loop, take() returns it.
//
// A released view that no one takes by the end of the event loop's turn is
// deleted, so a page never lingers out of sight: the new owner may not be
// open, or the item may be gone.
//
// Each view calls hold() for every page it makes or takes, and drop() or
// dropAll() when it deletes them. TabArea owns the one PageOwners and puts it
// in PageServices; without it, as in tests that do not need it, every view
// makes its own pages.
class PageOwners : public QObject {
    Q_OBJECT
public:
    explicit PageOwners(QObject *parent = nullptr);
    // Deletes the released views not taken yet.
    ~PageOwners() override;

    // The holder has made or taken the item's view.
    void hold(const QString &itemId, PageHolder *holder);
    // The holder deleted the item's view: forgets it, only if it is the holder.
    void drop(const QString &itemId, PageHolder *holder);
    // A view closing: forgets every page it holds.
    void dropAll(PageHolder *holder);
    // The holder gives up the item's view, taken out of its stack already.
    // The view waits for take() until the end of this turn of the event
    // loop, then it is deleted. A view released by a holder that no longer
    // holds the item, since another took over, is deleted the same way.
    void release(const QString &itemId, PageHolder *holder, ItemView *view);
    // The item's view for the holder by: a released one, else one released
    // now by its holder, if that is another and gives it up. nullptr when
    // there is none; by then makes its own. The caller calls hold() once the
    // view is in place.
    ItemView *take(const QString &itemId, PageHolder *by);

    PageHolder *holderOf(const QString &itemId) const;   // nullptr if none
    bool hasReleased(const QString &itemId) const;

private:
    // Deletes the released views not taken, on the next turn.
    void sweep();

    QHash<QString, PageHolder *> m_holders;          // by item id
    QHash<QString, QPointer<ItemView>> m_released;   // by item id, waiting for take()
    bool m_sweepQueued = false;
};

} // namespace mirantepages
