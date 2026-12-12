#pragma once

#include "kinds/ItemKind.h"

namespace mirantepages {

// The Web page kind: icon "page", address config.url. See
// docs/item-kinds.md#web-page.
class WebKind : public ItemKind {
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
    bool hasMobileVersion() const override;
    bool hasNewerChrome() const override;
    bool hasBrowserOnly() const override;
    bool hasZoom() const override;
    bool hasAutoRefresh() const override;
    QStringList viewKeys() const override;
    ItemView *createView(ItemContext &context) const override;
};

} // namespace mirantepages
