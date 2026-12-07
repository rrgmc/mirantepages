#pragma once

#include "kinds/ItemKind.h"

namespace mirantepages {

// The Markdown kind: icon "note", no address. See
// docs/item-kinds.md#markdown.
class MarkdownKind : public ItemKind {
public:
    QString id() const override;
    QString name() const override;
    QString iconName() const override;
    QString address(const QJsonObject &config) const override;
    bool acceptsUrl(const QUrl &url) const override;
    QJsonObject configFromUrl(const QUrl &url) const override;
    QJsonObject newConfig() const override;
    QString defaultTitle(const QJsonObject &config) const override;
    bool usesProfile() const override;
    QStringList viewKeys() const override;
    ItemView *createView(ItemContext &context) const override;
};

} // namespace mirantepages
