// An ItemContext for the views' tests. It keeps the config in memory and
// records what the view asks of it.
#pragma once

#include "kinds/ItemContext.h"

#include <QIcon>
#include <QJsonObject>
#include <QList>
#include <QStringList>
#include <QUrl>

#include <functional>
#include <optional>

namespace mirantepages {

class FakeItemContext : public ItemContext {
public:
    explicit FakeItemContext(const QJsonObject &config = {}, const QString &id = QStringLiteral("item-1"))
        : id(id), stored(config)
    {
    }

    QString id;
    QJsonObject stored;
    QWebEngineProfile *webProfile = nullptr;

    QList<QJsonObject> updates;
    QStringList titles;
    QList<QIcon> icons;
    QList<QList<QUrl>> browserOpens;
    QList<QList<QUrl>> chromeOpens;
    bool chromeAvailable = false;
    QList<QUrl> temporaryTabs;
    int newWindows = 0;
    bool addsLinks = true;
    bool canUpdate = true;
    QList<QUrl> addedLinks;
    std::optional<TabList> tabs;
    int fontSize = 0;   // markdownFontSize()

    int markdownFontSize() const override { return fontSize; }
    std::function<void(QWebEngineNewWindowRequest &)> onNewWindow;

    QString itemId() const override { return id; }
    QJsonObject config() const override { return stored; }

    // As the real context: nothing for a temporary tab or an equal config.
    void updateConfig(const QJsonObject &config) override
    {
        if (isTemporary() || config == stored)
            return;
        stored = config;
        updates << config;
    }

    bool canUpdateConfig() const override { return canUpdate; }
    void setPageTitle(const QString &title) override { titles << title; }
    void setPageIcon(const QIcon &icon) override { icons << icon; }
    QWebEngineProfile *profile() const override { return webProfile; }
    QIcon lineIcon(const QString &) const override { return {}; }
    void openInBrowser(const QList<QUrl> &urls) override { browserOpens << urls; }
    bool canOpenInChrome() const override { return chromeAvailable; }
    void openInChrome(const QList<QUrl> &urls) override { chromeOpens << urls; }
    void openTemporaryTab(const QUrl &url) override { temporaryTabs << url; }

    void openNewWindow(QWebEngineNewWindowRequest &request) override
    {
        ++newWindows;
        if (onNewWindow)
            onNewWindow(request);
    }

    bool canAddLink() const override { return addsLinks; }
    void addLink(const QUrl &url) override { addedLinks << url; }
    std::optional<TabList> tabList() const override { return tabs; }
};

} // namespace mirantepages
