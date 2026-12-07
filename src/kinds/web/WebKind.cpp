#include "kinds/web/WebKind.h"

#include <QCoreApplication>

namespace mirantepages {

QString WebKind::id() const { return QStringLiteral("web"); }

QString WebKind::name() const { return QCoreApplication::translate("WebKind", "Web page"); }

QString WebKind::iconName() const { return QStringLiteral("page"); }

// The saved address. See docs/item-kinds.md#saved-address.
QString WebKind::address(const QJsonObject &config) const { return config.value(QStringLiteral("url")).toString(); }

} // namespace mirantepages
