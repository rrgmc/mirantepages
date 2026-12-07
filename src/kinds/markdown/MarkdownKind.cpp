#include "kinds/markdown/MarkdownKind.h"

#include "kinds/markdown/MarkdownView.h"

#include <QCoreApplication>

namespace mirantepages {

QString MarkdownKind::id() const { return QStringLiteral("markdown"); }

QString MarkdownKind::name() const { return QCoreApplication::translate("MarkdownKind", "Markdown"); }

QString MarkdownKind::iconName() const { return QStringLiteral("note"); }

// A note has no address.
QString MarkdownKind::address(const QJsonObject &) const { return {}; }

// A note is never made from an address.
bool MarkdownKind::acceptsUrl(const QUrl &) const { return false; }
QJsonObject MarkdownKind::configFromUrl(const QUrl &) const { return {}; }

// A new note is empty, and "text" is missing when empty.
QJsonObject MarkdownKind::newConfig() const { return {}; }

QString MarkdownKind::defaultTitle(const QJsonObject &) const
{
    return QCoreApplication::translate("MarkdownKind", "Notes");
}

bool MarkdownKind::usesProfile() const { return false; }

// The view saves the text itself. See docs/item-kinds.md#markdown.
QStringList MarkdownKind::viewKeys() const { return {QStringLiteral("text")}; }

ItemView *MarkdownKind::createView(ItemContext &context) const { return new MarkdownView(context); }

} // namespace mirantepages
