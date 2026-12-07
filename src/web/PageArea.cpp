// Adapted from mirante-core src/web/PageArea.cpp.
#include "web/PageArea.h"

#include "web/WebPage.h"

#include <QVBoxLayout>
#include <QWebEngineProfile>
#include <QWebEngineView>

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
struct PageArea::Private {
    WebPage *page = nullptr;
    QWebEngineView *view = nullptr;
};

PageArea::PageArea(QWebEngineProfile *profile, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>())
{
    d->view = new QWebEngineView(this);
    d->page = new WebPage(profile ? profile : QWebEngineProfile::defaultProfile(), d->view);
    d->view->setPage(d->page);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(d->view);
}

PageArea::~PageArea() = default;

WebPage *PageArea::page() const { return d->page; }

QWebEngineView *PageArea::view() const { return d->view; }

void PageArea::reload() { d->view->reload(); }

bool PageArea::showsMessage() const { return false; }

QString PageArea::messageText() const { return {}; }

} // namespace mirantepages
