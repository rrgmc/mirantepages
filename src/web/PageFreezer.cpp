// Adapted from mirante-core src/web/PageFreezer.cpp.
#include "web/PageFreezer.h"

#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QPointer>
#include <QWebEnginePage>
#include <QWebEngineView>
#include <QWidget>

#include <utility>

namespace mirantepages {

namespace {

using State = QWebEnginePage::LifecycleState;

// Frozen when Chromium recommends Frozen or Discarded. Discarded is never
// used, because a discarded page loads again and loses its state. Qt refuses
// to freeze a visible page, and recommends Active for it, so the page must be
// not visible first.
void apply(QWebEnginePage *page)
{
    if (!page->isVisible() && page->recommendedState() != State::Active && page->lifecycleState() == State::Active)
        page->setLifecycleState(State::Frozen);
}

} // namespace

struct PageFreezer::Private {
    // The pages that freeze() saw in one window, and the connections that
    // follow them.
    struct Frozen {
        QList<QPointer<QWebEnginePage>> pages;
        QList<QMetaObject::Connection> connections;
    };

    PageFreezer *q = nullptr;
    QHash<QWidget *, Frozen> windows;

    void follow(Frozen &frozen, QWebEnginePage *page)
    {
        for (const QPointer<QWebEnginePage> &known : std::as_const(frozen.pages)) {
            if (known == page)
                return;
        }
        frozen.pages << page;
        // A minimised window has already hidden its views, which hid their
        // pages. A hidden app has not: its windows are only not exposed.
        page->setVisible(false);
        // The recommendation changes when the page stops loading or playing
        // sound.
        frozen.connections << QObject::connect(page, &QWebEnginePage::recommendedStateChanged, q,
                                               [page] { apply(page); });
        apply(page);
    }

    static void disconnectAll(const Frozen &frozen)
    {
        for (const QMetaObject::Connection &connection : frozen.connections)
            QObject::disconnect(connection);
    }
};

PageFreezer::PageFreezer(QObject *parent) : QObject(parent), d(std::make_unique<Private>()) { d->q = this; }

PageFreezer::~PageFreezer()
{
    for (const Private::Frozen &frozen : std::as_const(d->windows))
        Private::disconnectAll(frozen);
}

void PageFreezer::freeze(QWidget *window)
{
    if (!window)
        return;
    const bool known = d->windows.contains(window);
    Private::Frozen &frozen = d->windows[window];
    if (!known) {
        // A window deleted while frozen takes its views and their pages with
        // it, so it is only forgotten.
        frozen.connections << connect(window, &QObject::destroyed, this, [this, window] {
            const auto it = d->windows.find(window);
            if (it == d->windows.end())
                return;
            Private::disconnectAll(*it);
            d->windows.erase(it);
        });
    }
    // Only the views of this window: a dialog it owns, such as a sign-in
    // window, is a window of its own.
    const QList<QWebEngineView *> views = window->findChildren<QWebEngineView *>();
    for (QWebEngineView *view : views) {
        if (view->window() != window)
            continue;
        if (QWebEnginePage *page = view->page())
            d->follow(frozen, page);
    }
}

void PageFreezer::thaw(QWidget *window)
{
    const auto it = d->windows.find(window);
    if (it == d->windows.end())
        return;
    const Private::Frozen frozen = *it;
    d->windows.erase(it);
    Private::disconnectAll(frozen);
    for (const QPointer<QWebEnginePage> &page : frozen.pages) {
        if (!page)
            continue;
        if (page->lifecycleState() != State::Active)
            page->setLifecycleState(State::Active);
        // The current tab shows again. A hidden tab stays not visible, as its
        // view's hide event left it.
        const QWebEngineView *view = QWebEngineView::forPage(page);
        if (view && view->isVisible() && !page->isVisible())
            page->setVisible(true);
    }
}

bool PageFreezer::isFrozen(QWidget *window) const { return d->windows.contains(window); }

} // namespace mirantepages
