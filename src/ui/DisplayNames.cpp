#include "ui/DisplayNames.h"

#include "core/Entities.h"
#include "kinds/ItemKind.h"

#include <QCoreApplication>

namespace mirantepages::displaynames {

QString tabGroupName(const TabGroup &tabGroup)
{
    if (!tabGroup.name.isEmpty())
        return tabGroup.name;
    return QCoreApplication::translate("DisplayNames", "Untitled tab group");
}

QString itemTitle(const Item &item, const ItemKind *kind)
{
    if (!item.title.isEmpty())
        return item.title;
    if (kind) {
        const QString address = kind->address(item.config);
        if (!address.isEmpty())
            return address;
        const QString name = kind->name();
        if (!name.isEmpty())
            return name;
    }
    return QCoreApplication::translate("DisplayNames", "Untitled");
}

QString workspaceName(const WorkspaceInfo &workspace)
{
    if (!workspace.name.isEmpty())
        return workspace.name;
    return QCoreApplication::translate("DisplayNames", "Untitled workspace");
}

} // namespace mirantepages::displaynames
