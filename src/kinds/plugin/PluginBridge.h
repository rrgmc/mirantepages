#pragma once

#include "plugins/PluginSnapshot.h"

#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QString>

#include <optional>

namespace mirantepages {

class ItemContext;
class PluginLibrary;

// The object a plugin page reaches through QWebChannel, published as
// "mirante". One invokable method checks every call in one place: the rate,
// the method, the permission, then the arguments. See
// docs/research/plugin-system.md#pluginbridge-and-the-wire-protocol and
// decision 0072.
class PluginBridge : public QObject {
    Q_OBJECT
    Q_PROPERTY(QJsonObject info READ info CONSTANT)
public:
    // running: the snapshot the page loaded. library may be null, as in
    // tests; then data.set calls no noteUsed().
    PluginBridge(ItemContext &context, PluginSnapshotPtr running, PluginLibrary *library, QObject *parent = nullptr);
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
    // The page is being dropped: later calls, such as ones still queued on
    // the channel, are ignored and get no reply.
    void close() { m_closed = true; }

signals:
    // {"ok": true, "value": …} or {"ok": false, "code": "…", "message": "…"}
    void reply(int id, const QJsonObject &result);
    // "dataChanged": {"data": {…}}. Named so, since QObject::event() takes
    // the name event; api.js listens to it.
    void pageEvent(const QString &name, const QJsonObject &payload);

private:
    ItemContext &m_context;
    PluginSnapshotPtr m_running;
    PluginLibrary *m_library;
    QJsonObject m_info;
    // The data the page knows: its own last write, or what it last read or
    // was told. configChanged() tells it only of other data.
    std::optional<QJsonObject> m_pageData;
    bool m_closed = false;
    QElapsedTimer m_clock;                   // the rate's token bucket
    double m_tokens = 0;
};

} // namespace mirantepages
