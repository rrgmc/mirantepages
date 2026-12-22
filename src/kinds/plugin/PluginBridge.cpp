#include "kinds/plugin/PluginBridge.h"

#include "kinds/ItemContext.h"
#include "kinds/plugin/PluginServices.h"
#include "plugins/PluginFetchRules.h"
#include "plugins/PluginLibrary.h"
#include "web/PluginAccounts.h"
#include "web/PluginNetwork.h"
#include "web/PluginSecrets.h"

#include <QCoreApplication>
#include <QEvent>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QPointer>
#include <QSet>
#include <QStringDecoder>
#include <QTimer>
#include <QUrl>

#include <algorithm>

namespace mirantepages {

namespace {

const QString kData = QStringLiteral("data");
const QString kPluginVersion = QStringLiteral("pluginVersion");

// The rate's token bucket: 50 calls a second on average, bursts of 100.
constexpr double kCallsPerSecond = 50;
constexpr double kBurst = 100;

// data as compact JSON, and setTitle's text, at most.
constexpr qsizetype kMaxDataBytes = 256 * 1024;
constexpr qsizetype kMaxTitleLength = 200;
// The help text of accounts.request, at most.
constexpr qsizetype kMaxAccountHelp = 500;

const QString kFetch = QStringLiteral("fetch");
const QString kSecretsGet = QStringLiteral("secrets.get");
const QString kSecretsSet = QStringLiteral("secrets.set");
const QString kSecretsRemove = QStringLiteral("secrets.remove");
const QString kAccountsList = QStringLiteral("accounts.list");
const QString kAccountsRequest = QStringLiteral("accounts.request");
const QString kAccounts = QStringLiteral("accounts");
const QString kTabsList = QStringLiteral("tabs.list");
const QString kTabs = QStringLiteral("tabs");

// The calls of phases 1 and 2, tabs.list and the accounts. addItems belongs to a later phase, so it is
// unknown here, as any other name.
const QSet<QString> &knownMethods()
{
    static const QSet<QString> methods{
        QStringLiteral("data.get"), QStringLiteral("data.set"), QStringLiteral("setTitle"),
        QStringLiteral("openInBrowser"), QStringLiteral("openHere"), kFetch, kSecretsGet, kSecretsSet,
        kSecretsRemove, kTabsList, kAccountsList, kAccountsRequest};
    return methods;
}

// The permission each call needs in the running manifest. One table, so a
// later call cannot skip the check; calls not in it need none.
const QHash<QString, QString> &neededPermissions()
{
    static const QHash<QString, QString> permissions{
        {kFetch, QStringLiteral("fetch")},
        {kSecretsGet, QStringLiteral("secrets")},
        {kSecretsSet, QStringLiteral("secrets")},
        {kSecretsRemove, QStringLiteral("secrets")},
        {kTabsList, kTabs},
        {kAccountsList, kAccounts},
        {kAccountsRequest, kAccounts},
    };
    return permissions;
}

QJsonObject success(const QJsonValue &value = QJsonValue::Null)
{
    return {{QStringLiteral("ok"), true}, {QStringLiteral("value"), value}};
}

QJsonObject failure(const QString &code, const QString &message)
{
    return {{QStringLiteral("ok"), false}, {QStringLiteral("code"), code}, {QStringLiteral("message"), message}};
}

// The item's data, {} when it is missing or not an object.
QJsonObject dataOf(const QJsonObject &config) { return config.value(kData).toObject(); }

// A fetch answer as the page gets it: {status, headers, url} and body, as
// text, or bodyBase64 for arrayBuffer.
QJsonObject fetchValue(const FetchAnswer &answer, bool binary)
{
    QJsonObject headers;
    // Header values are bytes; the browser's Headers maps each byte to one
    // character, as Latin-1 does.
    for (const auto &[name, value] : answer.headers)
        headers.insert(QString::fromLatin1(name), QString::fromLatin1(value));
    QJsonObject result{
        {QStringLiteral("status"), answer.status},
        {QStringLiteral("headers"), headers},
        {QStringLiteral("url"), answer.url.toString(QUrl::FullyEncoded)},
    };
    if (binary) {
        result.insert(QStringLiteral("bodyBase64"), QString::fromLatin1(answer.body.toBase64()));
    } else {
        // As the browser's text(): bad bytes become replacement characters,
        // and a byte order mark at the start is skipped, so JSON.parse in
        // api.js reads what the server meant.
        QStringDecoder decode(QStringDecoder::Utf8);
        result.insert(QStringLiteral("body"), QString(decode(answer.body)));
    }
    return result;
}

// Starts its timer when the application's palette changes, as a change of
// appearance does: QGuiApplication then sends ApplicationPaletteChange to
// itself. A filter on the application sees every event of the app, so there
// is one for all bridges, and the timer makes the several changes of one
// change of appearance a single themeChanged.
class PaletteWatcher : public QObject {
public:
    explicit PaletteWatcher(QCoreApplication *app) : QObject(app), m_changed(new QTimer(this))
    {
        m_changed->setSingleShot(true);
        m_changed->setInterval(0);
        app->installEventFilter(this);
    }

    QTimer *changed() const { return m_changed; }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::ApplicationPaletteChange && watched == parent())
            m_changed->start();
        return QObject::eventFilter(watched, event);
    }

private:
    QTimer *m_changed;
};

// The timer bridges listen to, made with the first bridge; null without an
// application.
QTimer *paletteChanges()
{
    static QPointer<QTimer> timer;
    if (!timer) {
        if (QCoreApplication *app = QCoreApplication::instance())
            timer = (new PaletteWatcher(app))->changed();
    }
    return timer;
}

} // namespace

PluginBridge::PluginBridge(ItemContext &context, PluginSnapshotPtr running, const PluginServices &services,
                           QObject *parent)
    : QObject(parent),
      m_context(context),
      m_running(std::move(running)),
      m_library(services.library),
      m_network(services.network),
      m_secrets(services.secrets),
      m_accounts(services.accounts),
      m_requestAccount(services.requestAccount),
      m_tabsChanged(new QTimer(this)),
      m_tokens(kBurst)
{
    const QJsonObject config = m_context.config();
    const QJsonValue saved = config.value(kPluginVersion);
    const QString appVersion =
        m_library ? m_library->appVersion().toString() : QCoreApplication::applicationVersion();
    m_info = QJsonObject{
        {QStringLiteral("pluginId"), m_running ? m_running->manifest.id : QString()},
        {QStringLiteral("pluginVersion"), m_running ? m_running->manifest.version.toString() : QString()},
        {QStringLiteral("savedByVersion"), saved.isString() ? saved : QJsonValue(QJsonValue::Null)},
        {QStringLiteral("itemId"), m_context.itemId()},
        {QStringLiteral("appVersion"), appVersion},
        {QStringLiteral("apiVersion"), 1},
    };
    m_pageData = dataOf(config);
    if (hasPermission(kTabs))
        m_pageTabs = tabList();
    m_tabsChanged->setSingleShot(true);
    m_tabsChanged->setInterval(0);
    connect(m_tabsChanged, &QTimer::timeout, this, &PluginBridge::sendTabList);
    // A page acts for the workspace it was opened in, even when another
    // opens later.
    if (m_secrets)
        m_workspace = m_secrets->workspace();
    else if (m_accounts)
        m_workspace = m_accounts->workspace();
    if (m_accounts && hasPermission(kAccounts)) {
        connect(m_accounts, &PluginAccounts::changed, this, [this](const QString &workspaceId, const QStringList &of) {
            const QStringList &hosts = m_running->manifest.hosts;
            const bool ours = std::any_of(of.cbegin(), of.cend(), [&](const QString &h) { return hosts.contains(h); });
            if (!m_closed && workspaceId == m_workspace && ours)
                emit pageEvent(QStringLiteral("accountsChanged"), {{kAccounts, accountList()}});
        });
    }
    m_clock.start();

    if (QTimer *changes = paletteChanges()) {
        connect(changes, &QTimer::timeout, this, [this] {
            if (!m_closed)
                emit pageEvent(QStringLiteral("themeChanged"), {});
        });
    }
}

PluginBridge::~PluginBridge()
{
    if (m_network)
        m_network->cancel(this);
}

void PluginBridge::close()
{
    m_closed = true;
    if (m_network)
        m_network->cancel(this);
}

QJsonObject PluginBridge::info() const { return m_info; }

void PluginBridge::call(int id, const QString &method, const QJsonObject &args)
{
    // A dropped page acts on nothing, even when its plugin was turned off or
    // uninstalled just after it sent the call.
    if (m_closed)
        return;
    // The rate first, so a page that floods the bridge costs no more checks.
    const double seconds = double(m_clock.nsecsElapsed()) / 1e9;
    m_clock.restart();
    m_tokens = std::min(kBurst, m_tokens + seconds * kCallsPerSecond);
    if (m_tokens < 1) {
        emit reply(id, failure(QStringLiteral("rateLimited"), tr("More than %1 calls a second.").arg(kCallsPerSecond)));
        return;
    }
    m_tokens -= 1;

    if (!knownMethods().contains(method)) {
        emit reply(id, failure(QStringLiteral("unknownMethod"),
                               tr("This version of the app has no call named \"%1\".").arg(method)));
        return;
    }

    // The permission, before the arguments, so a plugin that did not ask
    // learns that first.
    if (const QString permission = neededPermissions().value(method);
        !permission.isEmpty() && !hasPermission(permission)) {
        emit reply(id, failure(QStringLiteral("notPermitted"),
                               tr("This plugin did not ask for the %1 permission.").arg(permission)));
        return;
    }

    if (method == kFetch) {
        callFetch(id, args);
        return;
    }
    if (method == kSecretsGet || method == kSecretsSet || method == kSecretsRemove) {
        callSecrets(id, method, args);
        return;
    }
    if (method == kAccountsList || method == kAccountsRequest) {
        if (!m_accounts || m_workspace.isEmpty())
            emit reply(id, failure(QStringLiteral("unavailable"), tr("This view has no accounts.")));
        else if (method == kAccountsList)
            emit reply(id, success(accountList()));
        else
            callAccountRequest(id, args);
        return;
    }
    if (method == kTabsList) {
        const std::optional<QJsonObject> list = tabList();
        if (!list) {
            emit reply(id, failure(QStringLiteral("unavailable"), tr("This view is not in a tab group.")));
            return;
        }
        m_pageTabs = list;
        emit reply(id, success(*list));
        return;
    }

    const auto badRequest = [&](const QString &message) {
        emit reply(id, failure(QStringLiteral("badRequest"), message));
    };

    if (method == QLatin1String("data.get")) {
        const QJsonObject data = dataOf(m_context.config());
        m_pageData = data;
        emit reply(id, success(data));
        return;
    }

    if (method == QLatin1String("data.set")) {
        const QJsonValue value = args.value(kData);
        if (!value.isObject()) {
            badRequest(tr("data.set needs an object."));
            return;
        }
        const QJsonObject data = value.toObject();
        if (QJsonDocument(data).toJson(QJsonDocument::Compact).size() > kMaxDataBytes) {
            emit reply(id, failure(QStringLiteral("tooLarge"), tr("The data is larger than 256 KB as JSON.")));
            return;
        }
        if (!m_context.canUpdateConfig()) {
            emit reply(id, failure(QStringLiteral("unavailable"), tr("The item cannot be changed now.")));
            return;
        }
        QJsonObject config = m_context.config();
        config.insert(kData, data);
        if (m_running)
            config.insert(kPluginVersion, m_running->manifest.version.toString());
        // Before updateConfig(), which may call configChanged() at once.
        m_pageData = data;
        m_context.updateConfig(config);
        if (m_library && m_running)
            m_library->noteUsed(m_running->manifest.id);
        emit reply(id, success());
        return;
    }

    if (method == QLatin1String("setTitle")) {
        const QJsonValue value = args.value(QStringLiteral("title"));
        if (!value.isString()) {
            badRequest(tr("setTitle needs a text."));
            return;
        }
        const QString title = value.toString();
        if (title.size() > kMaxTitleLength) {
            badRequest(tr("The title is longer than %1 characters.").arg(kMaxTitleLength));
            return;
        }
        m_context.setPageTitle(title);
        emit reply(id, success());
        return;
    }

    // openInBrowser and openHere: an http or https address with a host.
    const QJsonValue value = args.value(QStringLiteral("url"));
    const QUrl url = value.isString() ? QUrl(value.toString(), QUrl::StrictMode) : QUrl();
    const QString scheme = url.scheme().toLower();
    if (!url.isValid() || (scheme != QLatin1String("http") && scheme != QLatin1String("https"))
        || url.host().isEmpty()) {
        badRequest(tr("%1 needs an http or https address.").arg(method));
        return;
    }
    if (method == QLatin1String("openInBrowser")) {
        m_context.openInBrowser({url});
    } else {
        // The Inbox's previews have no tab group to open a tab from.
        if (!m_context.canAddLink()) {
            emit reply(id, failure(QStringLiteral("unavailable"), tr("This view cannot open tabs.")));
            return;
        }
        m_context.openTemporaryTab(url);
    }
    emit reply(id, success());
}

void PluginBridge::callFetch(int id, const QJsonObject &args)
{
    if (!m_network) {
        emit reply(id, failure(QStringLiteral("unavailable"), tr("This view cannot make requests.")));
        return;
    }
    // The permission check passed, so m_running is set.
    if (plugins::asksForAccount(args) && !hasPermission(kAccounts)) {
        emit reply(id, failure(QStringLiteral("notPermitted"),
                               tr("This plugin did not ask for the %1 permission.").arg(kAccounts)));
        return;
    }
    plugins::FetchCheck check = plugins::checkFetch(args, m_running->manifest.hosts, m_network->policy());
    if (!check.request) {
        emit reply(id, failure(check.code, check.message));
        return;
    }
    if (!check.request->account) {
        sendFetch(id, std::move(*check.request));
        return;
    }

    if (!m_accounts || m_workspace.isEmpty()) {
        emit reply(id, failure(QStringLiteral("unavailable"), tr("This view has no accounts.")));
        return;
    }
    const std::vector<PluginAccount> accounts = m_accounts->accounts(m_workspace);
    const QString host = check.request->url.host(QUrl::FullyEncoded).toLower();
    const PluginAccount *account = plugins::accountFor(accounts, host, *check.request->account);
    const auto noAccount = [host] {
        return failure(QStringLiteral("noAccount"), tr("There is no account for %1.").arg(host));
    };
    if (!account) {
        emit reply(id, noAccount());
        return;
    }
    // The token goes from the key store into the request, never to the page.
    // It is dropped with this bridge, its owner; the guard covers a closed
    // page.
    m_accounts->token(m_workspace, account->id, this,
                      [this, id, noAccount, account = *account,
                       request = std::move(*check.request)](const SecretAnswer &answer) {
                          if (m_closed)
                              return;
                          if (!answer.code.isEmpty()) {
                              emit reply(id, failure(answer.code, answer.message));
                              return;
                          }
                          // Gone from the key store by other means.
                          if (!answer.value) {
                              emit reply(id, noAccount());
                              return;
                          }
                          plugins::FetchCheck ready = plugins::addAccountHeader(
                              request, plugins::accountHeader(account, *answer.value));
                          if (ready.request)
                              sendFetch(id, std::move(*ready.request));
                          else
                              emit reply(id, failure(ready.code, ready.message));
                      });
}

void PluginBridge::sendFetch(int id, plugins::FetchRequest request)
{
    if (!m_network) {
        emit reply(id, failure(QStringLiteral("unavailable"), tr("This view cannot make requests.")));
        return;
    }
    const bool binary = request.binaryAnswer;
    // The network drops the answer once this bridge cancels or is
    // destroyed; the guard also covers an answer already on its way.
    QPointer<PluginBridge> self(this);
    m_network->fetch(m_running->manifest.id, m_running->manifest.hosts, std::move(request), this,
                     [self, id, binary](const FetchAnswer &answer) {
                         if (!self || self->m_closed)
                             return;
                         if (!answer.code.isEmpty())
                             emit self->reply(id, failure(answer.code, answer.message));
                         else
                             emit self->reply(id, success(fetchValue(answer, binary)));
                     });
}

void PluginBridge::callSecrets(int id, const QString &method, const QJsonObject &args)
{
    if (!m_secrets) {
        emit reply(id, failure(QStringLiteral("unavailable"), tr("This view cannot keep secrets.")));
        return;
    }
    const QJsonValue name = args.value(QStringLiteral("name"));
    if (!name.isString()) {
        emit reply(id, failure(QStringLiteral("badRequest"), tr("%1 needs a name.").arg(method)));
        return;
    }
    const QJsonValue value = args.value(QStringLiteral("value"));
    if (method == kSecretsSet && !value.isString()) {
        emit reply(id, failure(QStringLiteral("badRequest"), tr("A secret's value must be a text.")));
        return;
    }

    // PluginSecrets drops the answer once this bridge is destroyed; the
    // guard covers a closed page.
    QPointer<PluginBridge> self(this);
    const bool isGet = method == kSecretsGet;
    auto done = [self, id, isGet](const SecretAnswer &answer) {
        if (!self || self->m_closed)
            return;
        if (!answer.code.isEmpty())
            emit self->reply(id, failure(answer.code, answer.message));
        else if (isGet && answer.value)
            emit self->reply(id, success(*answer.value));
        else
            emit self->reply(id, success());
    };
    // The permission check passed, so m_running is set.
    const QString &pluginId = m_running->manifest.id;
    if (isGet)
        m_secrets->get(m_workspace, pluginId, name.toString(), this, std::move(done));
    else if (method == kSecretsSet)
        m_secrets->set(m_workspace, pluginId, name.toString(), value.toString(), this, std::move(done));
    else
        m_secrets->remove(m_workspace, pluginId, name.toString(), this, std::move(done));
}

QJsonArray PluginBridge::accountList() const
{
    QJsonArray list;
    if (!m_accounts)
        return list;
    for (const PluginAccount &account : m_accounts->accounts(m_workspace)) {
        if (!m_running->manifest.hosts.contains(account.host))
            continue;
        list.append(QJsonObject{
            {QStringLiteral("host"), account.host},
            {QStringLiteral("name"), account.name},
            {QStringLiteral("owners"), QJsonArray::fromStringList(account.owners)},
        });
    }
    return list;
}

void PluginBridge::callAccountRequest(int id, const QJsonObject &args)
{
    const auto badRequest = [&](const QString &message) {
        emit reply(id, failure(QStringLiteral("badRequest"), message));
    };
    // A text of at most max characters; empty when it is missing.
    bool valid = true;
    const auto text = [&](const QString &key, qsizetype max) {
        const QJsonValue value = args.value(key);
        if (!value.isUndefined() && !value.isNull() && (!value.isString() || value.toString().size() > max))
            valid = false;
        return value.toString().trimmed();
    };
    AccountRequest request;
    request.workspaceId = m_workspace;
    request.pluginName = m_running->manifest.name;
    request.host = text(QStringLiteral("host"), 253);
    request.owner = plugins::accountOwner(text(QStringLiteral("owner"), plugins::kMaxAccountOwner));
    request.name = text(QStringLiteral("name"), plugins::kMaxAccountName);
    request.header = text(QStringLiteral("header"), plugins::kMaxAccountName);
    request.help = text(QStringLiteral("help"), kMaxAccountHelp);
    if (!valid || request.host.isEmpty()) {
        badRequest(tr("accounts.request needs a host, and texts that are not too long."));
        return;
    }
    if (!request.header.isEmpty() && !plugins::isAllowedFetchHeader(request.header)) {
        badRequest(tr("The header %1 cannot be used.").arg(request.header));
        return;
    }
    if (!m_running->manifest.hosts.contains(request.host)) {
        emit reply(id, failure(QStringLiteral("hostNotAllowed"),
                               tr("The host %1 is not in the plugin's hosts.").arg(request.host)));
        return;
    }
    // A page the user does not see must not put a dialog over another.
    QPointer<PluginBridge> self(this);
    const bool shows = m_requestAccount && (!m_shown || m_shown())
                       && m_requestAccount(request, [self, id](bool saved) {
                              if (self && !self->m_closed)
                                  emit self->reply(id, success(saved));
                          });
    if (!shows && self && !m_closed)
        emit reply(id, failure(QStringLiteral("unavailable"), tr("The account cannot be asked for now.")));
}

void PluginBridge::configChanged()
{
    // Only what the page does not know yet: not its own write, nor what it
    // last read or was told.
    const QJsonObject data = dataOf(m_context.config());
    if (m_pageData && *m_pageData == data)
        return;
    m_pageData = data;
    emit pageEvent(QStringLiteral("dataChanged"), {{kData, data}});
}

bool PluginBridge::hasPermission(const QString &permission) const
{
    return m_running && m_running->manifest.permissions.contains(permission);
}

std::optional<QJsonObject> PluginBridge::tabList() const
{
    const std::optional<TabList> list = m_context.tabList();
    if (!list)
        return std::nullopt;
    QJsonArray tabs;
    for (const TabList::Entry &tab : list->tabs) {
        tabs.append(QJsonObject{
            {QStringLiteral("itemId"), tab.itemId},
            {QStringLiteral("kind"), tab.kind},
            {QStringLiteral("titlePrefix"), tab.titlePrefix},
            {QStringLiteral("title"), tab.title},
            {QStringLiteral("url"), tab.url.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(tab.url)},
        });
    }
    return QJsonObject{
        {QStringLiteral("group"),
         QJsonObject{{QStringLiteral("name"), list->groupName}, {QStringLiteral("focus"), list->focus}}},
        {kTabs, tabs},
    };
}

void PluginBridge::tabListChanged()
{
    if (!m_closed && hasPermission(kTabs))
        m_tabsChanged->start();
}

void PluginBridge::sendTabList()
{
    if (m_closed)
        return;
    // Nothing while the tab group is gone, as before its view closes.
    const std::optional<QJsonObject> list = tabList();
    if (!list || list == m_pageTabs)
        return;
    m_pageTabs = list;
    emit pageEvent(QStringLiteral("tabsChanged"), *list);
}

} // namespace mirantepages
