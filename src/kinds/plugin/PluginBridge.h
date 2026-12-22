#pragma once

#include "plugins/PluginFetchRules.h"
#include "plugins/PluginSnapshot.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QString>

#include <functional>
#include <optional>

class QTimer;

namespace mirantepages {

class ItemContext;
class PluginAccounts;
class PluginLibrary;
class PluginNetwork;
class PluginSecrets;
struct AccountRequest;
struct PluginServices;

// The object a plugin page reaches through QWebChannel, published as
// "mirante". One invokable method checks every call in one place: the rate,
// the method, the permission, then the arguments. See
// docs/research/plugin-system.md#pluginbridge-and-the-wire-protocol and
// decision 0072.
class PluginBridge : public QObject {
    Q_OBJECT
    Q_PROPERTY(QJsonObject info READ info CONSTANT)
public:
    // running: the snapshot the page loaded. Any service may be null, as in
    // tests: without the library data.set calls no noteUsed(); without the
    // network or the secrets their calls reject with unavailable. The
    // workspace of secrets is read here, once, as info is.
    PluginBridge(ItemContext &context, PluginSnapshotPtr running, const PluginServices &services,
                 QObject *parent = nullptr);
    // Cancels the page's requests, so their slots in the queue are freed.
    ~PluginBridge() override;

    // {pluginId, pluginVersion, savedByVersion, itemId, appVersion,
    // apiVersion: 1}, read when the page loads.
    QJsonObject info() const;

    // One API call. Answers with reply(id, …), at once or later.
    Q_INVOKABLE void call(int id, const QString &method, const QJsonObject &args);

    // The item's config changed: emits pageEvent("dataChanged") when data
    // differs from the page's own last write, or from what it last read or
    // was told. PluginView calls it from
    // configChanged().
    void configChanged();
    // The tab group that shows the page may have changed: emits
    // pageEvent("tabsChanged") on the next turn of the event loop, once for
    // several changes, when the plugin has the tabs permission and the list
    // differs from the one the page last had. PluginView calls it from
    // tabListChanged().
    void tabListChanged();
    // Whether the user sees the page now, asked before accounts.request
    // shows a dialog over it. Without it, as in tests, they do.
    void setShown(std::function<bool()> shown) { m_shown = std::move(shown); }
    // The page is being dropped: later calls, such as ones still queued on
    // the channel, are ignored and get no reply, and so are the answers of
    // calls still running. Its requests are cancelled.
    void close();

signals:
    // {"ok": true, "value": …} or {"ok": false, "code": "…", "message": "…"}
    void reply(int id, const QJsonObject &result);
    // "dataChanged": {"data": {…}}, and "themeChanged": {} when the
    // application's palette changes, so api.js loads the style kit's
    // theme-1.css again. Named so, since QObject::event() takes the name
    // event; api.js listens to it.
    void pageEvent(const QString &name, const QJsonObject &payload);

private:
    void callFetch(int id, const QJsonObject &args);
    void callSecrets(int id, const QString &method, const QJsonObject &args);
    void callAccountRequest(int id, const QJsonObject &args);
    // Sends a checked request, once its account's header is in it.
    void sendFetch(int id, plugins::FetchRequest request);
    // The accounts of the manifest's hosts, without their tokens.
    QJsonArray accountList() const;

    bool hasPermission(const QString &permission) const;
    // The context's list as the page gets it; nothing without a tab group.
    std::optional<QJsonObject> tabList() const;
    void sendTabList();

    ItemContext &m_context;
    PluginSnapshotPtr m_running;
    PluginLibrary *m_library;
    // Guarded: a page dropped with deleteLater() may outlive them.
    QPointer<PluginNetwork> m_network;
    QPointer<PluginSecrets> m_secrets;
    QPointer<PluginAccounts> m_accounts;
    std::function<bool(const AccountRequest &, std::function<void(bool)>)> m_requestAccount;
    std::function<bool()> m_shown;
    QString m_workspace;   // the secrets' and accounts' workspace when the page loaded
    QJsonObject m_info;
    // The data the page knows: its own last write, or what it last read or
    // was told. configChanged() tells it only of other data.
    std::optional<QJsonObject> m_pageData;
    // The same for the tabs: the list when the page loaded, or the one it
    // last read or was told.
    std::optional<QJsonObject> m_pageTabs;
    QTimer *m_tabsChanged;   // makes several changes one event
    bool m_closed = false;
    QElapsedTimer m_clock;                   // the rate's token bucket
    double m_tokens = 0;
};

} // namespace mirantepages
