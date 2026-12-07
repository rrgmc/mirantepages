#include "kinds/web/WebKind.h"

#include <QCoreApplication>

namespace mirantepages {

QString WebKind::id() const { return QStringLiteral("web"); }

QString WebKind::name() const { return QCoreApplication::translate("WebKind", "Web page"); }

QString WebKind::iconName() const { return QStringLiteral("page"); }

// The saved address. See docs/item-kinds.md#saved-address.
QString WebKind::address(const QJsonObject &config) const { return config.value(QStringLiteral("url")).toString(); }

// T0 stubs. Task T2 implements these.
bool WebKind::acceptsUrl(const QUrl &) const { return false; }
QJsonObject WebKind::configFromUrl(const QUrl &) const { return {}; }
QJsonObject WebKind::newConfig() const { return {}; }
QString WebKind::defaultTitle(const QJsonObject &) const { return {}; }

} // namespace mirantepages
