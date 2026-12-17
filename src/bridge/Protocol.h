#pragma once

#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QString>

#include <memory>

namespace mirantepages {

class DeviceSettings;
class GroupFilter;
class Model;
class Store;

// The protocol's error codes. See docs/plans/m4-browser-extension.md#protocolhandler.
namespace protocol {
inline constexpr char kBadRequest[] = "badRequest";
inline constexpr char kUnknownType[] = "unknownType";
inline constexpr char kProtocolMismatch[] = "protocolMismatch";
inline constexpr char kNoWorkspace[] = "noWorkspace";
inline constexpr char kReadOnly[] = "readOnly";
inline constexpr char kUnknownTabGroup[] = "unknownTabGroup";
inline constexpr char kUnknownTask[] = "unknownTask";
inline constexpr char kTooManyItems[] = "tooManyItems";
// Sent by the host, never by the app.
inline constexpr char kAppNotRunning[] = "appNotRunning";
inline constexpr char kTooLarge[] = "tooLarge";

inline constexpr int kMaxItems = 500;        // per addItems request, and addresses per findPages
inline constexpr int kMaxTitleLength = 500;  // titles and tab group names are cut to it

// {"type": "error", "replyTo": id, "code": code, "message": message}.
QJsonObject errorReply(const QJsonValue &id, const QString &code, const QString &message);
} // namespace protocol

// What one connection has said about itself, kept by the server per
// connection and updated by hello.
struct ConnectionInfo {
    bool helloDone = false;
    int protocol = 0;           // the extension's, from hello
    QString extensionVersion;   // from hello
    // True after a hello whose protocol differs from the app's.
    bool mismatch() const;
};

// Answers the extension's requests, as docs/browser-extension.md#protocol
// says, against the model. It knows nothing of sockets, so tests call it
// with JSON. Changes go through the model's setters, and Store writes them
// as any other change.
class ProtocolHandler : public QObject {
    Q_OBJECT
public:
    ProtocolHandler(Model &model, DeviceSettings &settings, QObject *parent = nullptr);
    ~ProtocolHandler() override;

    // The store, for the workspace's folder (the recent destinations),
    // isReadOnly() and canChange(). Null, the default, allows every change
    // and takes the folder from setWorkspaceDir(). It must outlive this
    // object.
    void setStore(const Store *store);
    void setWorkspaceDir(const QString &dir);   // only without a store
    // The toolbar's group filter: listDestinations and findPages name only
    // what it shows, and new Inbox entries take its group. Null, the
    // default, shows everything. It must outlive this object. See
    // docs/ui.md#group-filter.
    void setGroupFilter(const GroupFilter *filter);

    // The answer to one message from the extension: an answer with the
    // request's type and "replyTo", or an error. An empty object when the
    // message is not a request: no "id", or an answer ("replyTo") to a
    // request of the app's. connection is updated by hello.
    QJsonObject handle(const QJsonObject &message, ConnectionInfo &connection);

signals:
    // openInApp with a known tab group, and the item to show in it, or
    // empty for its current one.
    void openInAppRequested(const QString &tabGroupId, const QString &itemId);
    // openInApp with inbox: the Inbox, with the entry to select, or empty.
    void openInboxRequested(const QString &entryId);
    // addItems saved items in a tab group, new or not, in their order. Not
    // for the Inbox, whose entries have no row in the sidebar.
    void itemsAdded(const QString &tabGroupId, const QStringList &itemIds);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
