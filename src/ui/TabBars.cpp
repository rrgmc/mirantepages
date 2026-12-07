// Adapted from mirante-core src/ui/RootTabBar.cpp.
#include "ui/TabBars.h"

#include <QFont>
#include <QStyleOptionTab>
#include <QStylePainter>
#include <QTabBar>
#include <QVariant>

namespace mirantepages::tabbar {

namespace {

// The dynamic property AppStyle reads; see AppStyle.cpp.
const char *const selectionHiddenProperty = "mirantepagesSelectionHidden";

// QTabBar::initStyleOption is protected. A pointer to it taken through a
// subclass is a pointer to QTabBar's member, so it can be called on any bar.
struct OptionAccess : QTabBar
{
    static void init(const QTabBar *bar, QStyleOptionTab *option, int index)
    {
        constexpr auto method = &OptionAccess::initStyleOption;
        (bar->*method)(option, index);
    }
};

} // namespace

void paintTabs(QTabBar *bar, const std::function<bool(int)> &italic)
{
    QStylePainter painter(bar);
    const QFont normal = bar->font();
    QFont italicFont = normal;
    italicFont.setItalic(true);
    const bool shown = selectionShown(bar);

    auto drawTab = [&](int index) {
        QStyleOptionTab option;
        OptionAccess::init(bar, &option, index);
        if (!shown)
            option.state &= ~QStyle::State_Selected;
        painter.drawControl(QStyle::CE_TabBarTabShape, option);
        painter.setFont(italic && italic(index) ? italicFont : normal);
        painter.drawControl(QStyle::CE_TabBarTabLabel, option);
        painter.setFont(normal);
    };

    const int selected = bar->currentIndex();
    for (int i = 0; i < bar->count(); ++i) {
        if (i != selected && bar->isTabVisible(i))
            drawTab(i);
    }
    if (selected >= 0 && bar->isTabVisible(selected))
        drawTab(selected);
}

void setSelectionShown(QTabBar *bar, bool shown)
{
    if (selectionShown(bar) == shown)
        return;
    bar->setProperty(selectionHiddenProperty, !shown);
    bar->update();
    // The close buttons paint the current tab's state too.
    for (QWidget *child : bar->findChildren<QWidget *>(Qt::FindDirectChildrenOnly))
        child->update();
}

bool selectionShown(const QTabBar *bar) { return !bar->property(selectionHiddenProperty).toBool(); }

} // namespace mirantepages::tabbar
