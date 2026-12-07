#pragma once

#include <QJsonObject>
#include <QString>
#include <QUrl>

namespace mirantepages {

// What an item is and how its tab shows it. See docs/item-kinds.md. M1 needs
// a kind's name, icon and address, and M2 what the item dialog needs; the
// rest comes in M3.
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
};

} // namespace mirantepages
