#include "ui/NewItemMenu.h"

#include "kinds/KindRegistry.h"
#include "ui/LineIcons.h"

#include <QAction>
#include <QCoreApplication>
#include <QMenu>

namespace mirantepages {

namespace {

QString tr(const char *text) { return QCoreApplication::translate("NewItemMenu", text); }

// The menus named the two built-in kinds this way before kinds offered
// choices, and the shortcuts' help still does; other kinds' choices show
// their own names, such as a plugin's.
QString actionText(const NewItemChoice &choice)
{
    if (choice.kindId == QLatin1String("web"))
        return tr("New Web Page");
    if (choice.kindId == QLatin1String("markdown"))
        return tr("New Markdown Note");
    // A name from a plugin: an & in it is shown, not taken as a shortcut.
    return QString(choice.name).replace(QLatin1Char('&'), QStringLiteral("&&"));
}

} // namespace

void NewItemMenu::fill(QMenu *menu, const KindRegistry &kinds, std::function<void(const NewItemChoice &)> chosen,
                       const QStringList &only, bool enabled)
{
    if (!menu)
        return;
    for (const ItemKind *kind : kinds.all()) {
        if (!only.isEmpty() && !only.contains(kind->id()))
            continue;
        for (const NewItemChoice &choice : kind->newItemChoices()) {
            QAction *action = menu->addAction(actionText(choice));
            action->setIcon(choice.icon.isNull() ? lineIcon(kind->iconName()) : choice.icon);
            action->setEnabled(enabled);
            // The choice is copied, so the action works after the kind's
            // list has changed, as when a plugin is uninstalled meanwhile.
            QObject::connect(action, &QAction::triggered, menu, [chosen, choice] {
                if (chosen)
                    chosen(choice);
            });
        }
    }
}

} // namespace mirantepages
