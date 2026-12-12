#pragma once

#include "kinds/ItemView.h"

#include <QIcon>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <vector>

namespace mirantepages {

class ItemContext;

// One entry a kind offers in the + menus and the new-item dialogs. See
// decision 0075.
struct NewItemChoice {
    QString kindId;        // the kind that makes the item
    QString name;          // shown in the menu
    QIcon icon;            // null: the kind's line icon
    QJsonObject config;    // the new item's config
    QString title;         // the new item's title
};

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
    // The entries this kind adds to the + menus and the new-item dialogs.
    // The default is one entry: id(), name(), a null icon, newConfig() and
    // defaultTitle(newConfig()). A kind that returns none is not offered for
    // new items, as the plugin kind while plugins are off.
    virtual std::vector<NewItemChoice> newItemChoices() const
    {
        const QJsonObject config = newConfig();
        return {NewItemChoice{id(), name(), QIcon(), config, defaultTitle(config)}};
    }

    // The members below have defaults for the fake kinds of tests. Both real
    // kinds override them.

    // Whether the item dialog offers a profile choice. Web: true.
    virtual bool usesProfile() const { return false; }
    // Whether the item can show a site's mobile version, as config.mobile
    // (decision 0041). Web: true; Markdown keeps the default.
    virtual bool hasMobileVersion() const { return false; }
    // Whether the item can report a newer Chrome version to its site, as
    // config.newerChrome (decision 0058). Web: true; Markdown keeps the
    // default.
    virtual bool hasNewerChrome() const { return false; }
    // Whether the item can open only in the browser, as config.browserOnly
    // (decision 0089): its tab then shows a panel with Open in Browser, and
    // loads no page. Web: true; Markdown keeps the default.
    virtual bool hasBrowserOnly() const { return false; }
    // Whether the item keeps a zoom factor in config.zoom, which the tab's
    // menu can reset. Web: true; Markdown keeps the default.
    virtual bool hasZoom() const { return false; }
    // Whether the item can reload its page on its own every few seconds or
    // minutes, as config.refresh. Web: true; Markdown keeps the default.
    virtual bool hasAutoRefresh() const { return false; }
    // The config keys the view saves itself and follows in configChanged().
    // A change to other keys makes the view again. Web: url, zoom, mobile,
    // newerChrome, refresh.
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

// Whether an item's config asks for its site's mobile version, for a kind
// whose hasMobileVersion() is true (decision 0041).
inline bool showsMobileVersion(const QJsonObject &config)
{
    return config.value(QStringLiteral("mobile")).toBool();
}

// Whether an item's config asks to report a newer Chrome version, for a
// kind whose hasNewerChrome() is true (decision 0058).
inline bool reportsNewerChrome(const QJsonObject &config)
{
    return config.value(QStringLiteral("newerChrome")).toBool();
}

// Whether an item's config asks to open only in the browser, for a kind
// whose hasBrowserOnly() is true (decision 0089).
inline bool opensOnlyInBrowser(const QJsonObject &config)
{
    return config.value(QStringLiteral("browserOnly")).toBool();
}

// Whether an item's config keeps a zoom other than 1, for a kind whose
// hasZoom() is true.
inline bool hasSavedZoom(const QJsonObject &config) { return config.contains(QStringLiteral("zoom")); }

// The config at the default zoom.
inline QJsonObject withoutZoom(QJsonObject config)
{
    config.remove(QStringLiteral("zoom"));
    return config;
}

// How often an item's page reloads on its own, in seconds, for a kind whose
// hasAutoRefresh() is true; 0 for never. A value that is not a positive whole
// number counts as never.
inline int autoRefreshSeconds(const QJsonObject &config)
{
    const QJsonValue value = config.value(QStringLiteral("refresh"));
    if (!value.isDouble())
        return 0;
    const double seconds = value.toDouble();
    return seconds >= 1 && seconds <= 24 * 60 * 60 && seconds == double(int(seconds)) ? int(seconds) : 0;
}

// The config that reloads every few seconds, or without the key for 0.
inline QJsonObject withAutoRefresh(QJsonObject config, int seconds)
{
    if (seconds > 0)
        config.insert(QStringLiteral("refresh"), seconds);
    else
        config.remove(QStringLiteral("refresh"));
    return config;
}

// The config with the mobile version on, or without the key when off.
inline QJsonObject withMobileVersion(QJsonObject config, bool on)
{
    if (on)
        config.insert(QStringLiteral("mobile"), true);
    else
        config.remove(QStringLiteral("mobile"));
    return config;
}

// The config that reports a newer Chrome version, or without the key when
// off.
inline QJsonObject withNewerChrome(QJsonObject config, bool on)
{
    if (on)
        config.insert(QStringLiteral("newerChrome"), true);
    else
        config.remove(QStringLiteral("newerChrome"));
    return config;
}

// The config that opens only in the browser, or without the key when off.
inline QJsonObject withBrowserOnly(QJsonObject config, bool on)
{
    if (on)
        config.insert(QStringLiteral("browserOnly"), true);
    else
        config.remove(QStringLiteral("browserOnly"));
    return config;
}

} // namespace mirantepages
