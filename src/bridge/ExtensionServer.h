#pragma once

#include "bridge/ExtensionLink.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

#include <memory>

namespace mirantepages {

class DeviceSettings;
class Model;
class ProtocolHandler;
class Store;

// The app's end of the extension: a QLocalServer that mirantepages-host
// connects to, one JSON object per line each way. Requests go to its
// ProtocolHandler. See docs/plans/m4-browser-extension.md#extensionserver.
//
// - A connection counts as the extension once its hello has the app's
//   protocol. openTabs() goes to the latest such connection.
// - On Model::modelReset() and Model::workspaceChanged(), every connection
//   that said hello gets {"type": "workspaceChanged"}.
// - A line that is not a JSON object is dropped; one over the limit closes
//   the connection.
class ExtensionServer : public QObject, public ExtensionLink {
    Q_OBJECT
public:
    ExtensionServer(Model &model, DeviceSettings &settings, QObject *parent = nullptr);
    ~ExtensionServer() override;

    ProtocolHandler &handler();
    void setStore(const Store *store);   // passed to the handler

    // Listens on name, by default extension::serverName(), with
    // QLocalServer::UserAccessOption. When another live server has the name,
    // returns false and leaves it alone, so only the first instance on a
    // computer serves the extension. A stale name, with nothing answering, is
    // removed and taken.
    bool listen(const QString &name = {});
    bool isListening() const;
    QString serverName() const;   // empty when not listening

    // ExtensionLink
    bool extensionConnected() const override;
    void openTabs(const QList<QUrl> &urls, const QString &groupName, const QString &colour) override;

    // The extensionVersion of the latest connection counted as the
    // extension, or empty.
    QString extensionVersion() const;

signals:
    void extensionConnectedChanged(bool connected);
    // extensionVersion() changed, such as when a newer connection with
    // another version became the latest; also when it becomes empty.
    void extensionVersionChanged(const QString &version);
    // The handler's signals, passed on.
    void openInAppRequested(const QString &tabGroupId, const QString &itemId);
    void openInboxRequested(const QString &entryId);
    void itemsAdded(const QString &tabGroupId, const QStringList &itemIds);

private:
    // Emits the two signals above for what changed since the last call.
    void updateState();

    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
