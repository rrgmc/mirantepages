#include "kinds/markdown/MarkdownKind.h"

#include <QCoreApplication>

namespace mirantepages {

QString MarkdownKind::id() const { return QStringLiteral("markdown"); }

QString MarkdownKind::name() const { return QCoreApplication::translate("MarkdownKind", "Markdown"); }

QString MarkdownKind::iconName() const { return QStringLiteral("note"); }

// A note has no address.
QString MarkdownKind::address(const QJsonObject &) const { return {}; }

} // namespace mirantepages
