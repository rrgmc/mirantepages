#include "kinds/markdown/MarkdownKind.h"

#include <QCoreApplication>

namespace mirantepages {

QString MarkdownKind::id() const { return QStringLiteral("markdown"); }

QString MarkdownKind::name() const { return QCoreApplication::translate("MarkdownKind", "Markdown"); }

QString MarkdownKind::iconName() const { return QStringLiteral("note"); }

// A note has no address.
QString MarkdownKind::address(const QJsonObject &) const { return {}; }

// T0 stubs. Task T2 implements these.
bool MarkdownKind::acceptsUrl(const QUrl &) const { return false; }
QJsonObject MarkdownKind::configFromUrl(const QUrl &) const { return {}; }
QJsonObject MarkdownKind::newConfig() const { return {}; }
QString MarkdownKind::defaultTitle(const QJsonObject &) const { return {}; }

} // namespace mirantepages
