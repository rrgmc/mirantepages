#pragma once

#include <QJsonObject>
#include <QString>

namespace mirantepages {

// What an item is and how its tab shows it. See docs/item-kinds.md. M1 needs
// only a kind's name, icon and address; the rest comes in M3.
class ItemKind {
public:
    virtual ~ItemKind() = default;
    virtual QString id() const = 0;        // "web", "markdown"
    virtual QString name() const = 0;      // through tr(): "Web page", "Markdown"
    virtual QString iconName() const = 0;  // a line icon in resources/icons, without ".svg"
    // The address the item shows, such as config.url for a web page. Empty if none.
    virtual QString address(const QJsonObject &config) const = 0;
};

} // namespace mirantepages
