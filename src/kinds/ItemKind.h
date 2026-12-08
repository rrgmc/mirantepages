#pragma once

#include "kinds/ItemView.h"

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace mirantepages {

class ItemContext;

// What an item is and how its tab shows it. See docs/item-kinds.md.
class ItemKind {
public:
    virtual ~ItemKind() = default;
    virtual QString id() const = 0;        // "web", "markdown"
    virtual QString name() const = 0;      // through tr(): "Web page", "Markdown"
    virtual QString iconName() const = 0;  // a line icon in resources/icons, without ".svg"
    // The address the item shows, such as config.url for a web page. Empty if none.
    virtual QString address(const QJsonObject &config) const = 0;
    // Whether a pasted, dropped or typed address can make an item of this
    // kind. Web: http and https. Markdown: none.
    virtual bool acceptsUrl(const QUrl &url) const = 0;
    // The configuration for an item made from such an address. Web:
    // {"url": the address}. Markdown: {}.
    virtual QJsonObject configFromUrl(const QUrl &url) const = 0;
    // The configuration of a new item made without an address: {} for both.
    virtual QJsonObject newConfig() const = 0;
    // A title for a new item. Web: the host of config.url, without "www.".
    // Markdown: "Notes", through tr().
    virtual QString defaultTitle(const QJsonObject &config) const = 0;

    // The members below have defaults for the fake kinds of tests. Both real
    // kinds override them.

    // Whether the item dialog offers a profile choice. Web: true.
    virtual bool usesProfile() const { return false; }
    // Whether the item can show a site's mobile version, as config.mobile
    // (decision 0039). Web: true; Markdown keeps the default.
    virtual bool hasMobileVersion() const { return false; }
    // The config keys the view saves itself and follows in configChanged().
    // A change to other keys makes the view again. Web: url, zoom, mobile.
    // Markdown: text.
    virtual QStringList viewKeys() const { return {}; }
    // Makes the tab's view. The context outlives the view. The default is a
    // light view that shows nothing.
    virtual ItemView *createView(ItemContext &context) const
    {
        (void)context;
        return new ItemView;
    }
};

} // namespace mirantepages
