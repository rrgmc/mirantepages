// Adapted from mirante-core src/ui/MainWindow.cpp, its root tab bar and pages.
#include "ui/TabArea.h"

#include "ui/PageServices.h"
#include "ui/TabGroupView.h"
#include "ui/TopTabBar.h"

#include <QEvent>

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
struct TabArea::Private {
    TopTabBar *tabBar = nullptr;
};

TabArea::TabArea(PageServices &, bool, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>())
{
    d->tabBar = new TopTabBar(this);
}

TabArea::~TabArea() = default;

TopTabBar *TabArea::tabBar() const { return d->tabBar; }

TabGroupView *TabArea::openTabGroup(const QString &, const QString &) { return nullptr; }

void TabArea::addTab(const QString &, QWidget *, const QIcon &, const QString &) {}

void TabArea::closeTab(const QString &) {}

QWidget *TabArea::takeTab(const QString &) { return nullptr; }

void TabArea::closeAll() {}

QStringList TabArea::openTabs() const { return {}; }

QString TabArea::currentTab() const { return {}; }

void TabArea::setCurrentTab(const QString &) {}

QWidget *TabArea::view(const QString &) const { return nullptr; }

TabGroupView *TabArea::tabGroupView(const QString &) const { return nullptr; }

TabGroupView *TabArea::currentTabGroupView() const { return nullptr; }

void TabArea::changeEvent(QEvent *event) { QWidget::changeEvent(event); }

} // namespace mirantepages
