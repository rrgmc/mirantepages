#include "kinds/plugin/PluginBridge.h"

#include "kinds/ItemContext.h"
#include "plugins/PluginLibrary.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonValue>
#include <QSet>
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

// The calls of phase 1. fetch, secrets.* and addItems belong to later
// phases, so they are unknown here, as any other name.
const QSet<QString> &knownMethods()
{
    static const QSet<QString> methods{QStringLiteral("data.get"), QStringLiteral("data.set"),
                                       QStringLiteral("setTitle"), QStringLiteral("openInBrowser"),
                                       QStringLiteral("openHere")};
    return methods;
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

} // namespace

PluginBridge::PluginBridge(ItemContext &context, PluginSnapshotPtr running, PluginLibrary *library, QObject *parent)
    : QObject(parent), m_context(context), m_running(std::move(running)), m_library(library), m_tokens(kBurst)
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
    m_clock.start();
}

PluginBridge::~PluginBridge() = default;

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

    // Phase 1's calls need no permission, so the manifest is not asked. Phase
    // 2 checks fetch and secrets against it here.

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

} // namespace mirantepages
