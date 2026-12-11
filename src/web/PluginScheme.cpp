#include "web/PluginScheme.h"

#include "web/PluginTheme.h"

#include <QBuffer>
#include <QFile>
#include <QHash>
#include <QMultiMap>
#include <QUrl>
#include <QWebEngineUrlRequestJob>
#include <QWebEngineUrlScheme>

namespace mirantepages {

namespace {

// The policy of every reply. script-src 'self' allows no inline script, no
// eval and no WebAssembly; the request interceptor is the real boundary, and
// this is a second layer. webrtc 'block' is not enforced by the Chromium of
// Qt 6.10 and costs nothing until it is.
const char kContentSecurityPolicy[] =
    "default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data: blob:; "
    "font-src 'self' data:; connect-src 'self'; frame-src 'none'; object-src 'none'; base-uri 'none'; "
    "form-action 'none'; webrtc 'block'";

const QString kReservedFolder = QStringLiteral("_mirante/");
const QString kApiScript = QStringLiteral("_mirante/api.js");
const QString kWebChannelScript = QStringLiteral("_mirante/qwebchannel.js");
// Compiled into Qt WebEngine Core.
const QString kWebChannelResource = QStringLiteral(":/qtwebchannel/qwebchannel.js");

QByteArray mimeTypeFor(const QString &path)
{
    static const QHash<QString, QByteArray> types = {
        {QStringLiteral("html"), QByteArrayLiteral("text/html")},
        {QStringLiteral("js"), QByteArrayLiteral("text/javascript")},
        {QStringLiteral("mjs"), QByteArrayLiteral("text/javascript")},
        {QStringLiteral("css"), QByteArrayLiteral("text/css")},
        {QStringLiteral("json"), QByteArrayLiteral("application/json")},
        {QStringLiteral("svg"), QByteArrayLiteral("image/svg+xml")},
        {QStringLiteral("png"), QByteArrayLiteral("image/png")},
        {QStringLiteral("jpg"), QByteArrayLiteral("image/jpeg")},
        {QStringLiteral("jpeg"), QByteArrayLiteral("image/jpeg")},
        {QStringLiteral("gif"), QByteArrayLiteral("image/gif")},
        {QStringLiteral("webp"), QByteArrayLiteral("image/webp")},
        {QStringLiteral("ico"), QByteArrayLiteral("image/x-icon")},
        {QStringLiteral("woff"), QByteArrayLiteral("font/woff")},
        {QStringLiteral("woff2"), QByteArrayLiteral("font/woff2")},
        {QStringLiteral("ttf"), QByteArrayLiteral("font/ttf")},
        {QStringLiteral("txt"), QByteArrayLiteral("text/plain")},
    };
    // The text after the last dot of the last name, "gz" for "a.tar.gz",
    // taken from the text alone, since the path is no file on disk.
    const QString name = path.mid(path.lastIndexOf(QLatin1Char('/')) + 1);
    const qsizetype dot = name.lastIndexOf(QLatin1Char('.'));
    const QString suffix = dot < 0 ? QString() : name.mid(dot + 1).toLower();
    return types.value(suffix, QByteArrayLiteral("application/octet-stream"));
}

QByteArray webChannelScript()
{
    QFile file(kWebChannelResource);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

} // namespace

namespace plugins {

void registerScheme()
{
    // Registering twice is refused by Qt with a warning, and the scheme is
    // the same either way.
    static bool registered = false;
    if (registered)
        return;
    registered = true;
    QWebEngineUrlScheme scheme(kScheme);
    scheme.setSyntax(QWebEngineUrlScheme::Syntax::Host);
    // A secure context whose pages can fetch their own files. Not
    // LocalScheme, LocalAccessAllowed, ServiceWorkersAllowed,
    // ContentSecurityPolicyIgnored or CorsEnabled: see
    // docs/research/plugin-system.md#pluginscheme.
    scheme.setFlags(QWebEngineUrlScheme::SecureScheme | QWebEngineUrlScheme::FetchApiAllowed);
    QWebEngineUrlScheme::registerScheme(scheme);
}

QByteArray contentSecurityPolicy() { return QByteArray(kContentSecurityPolicy); }

} // namespace plugins

PluginSchemeHandler::PluginSchemeHandler(QString pluginId, std::function<PluginSnapshotPtr()> snapshot,
                                         QObject *parent)
    : QWebEngineUrlSchemeHandler(parent), m_pluginId(std::move(pluginId)), m_snapshot(std::move(snapshot))
{
}

PluginSchemeHandler::~PluginSchemeHandler() = default;

void PluginSchemeHandler::setApiScript(const QByteArray &script) { m_apiScript = script; }

void PluginSchemeHandler::setUiStyleSheet(const QByteArray &styleSheet) { m_uiStyleSheet = styleSheet; }

void PluginSchemeHandler::requestStarted(QWebEngineUrlRequestJob *job)
{
    const QUrl url = job->requestUrl();
    if (url.scheme() != QLatin1String(plugins::kScheme) || url.host() != m_pluginId
        || job->requestMethod() != QByteArrayLiteral("GET")) {
        job->fail(QWebEngineUrlRequestJob::UrlInvalid);
        return;
    }
    // Asked once per request, so a request never mixes two snapshots.
    const PluginSnapshotPtr snapshot = m_snapshot ? m_snapshot() : nullptr;
    if (!snapshot) {
        job->fail(QWebEngineUrlRequestJob::UrlNotFound);
        return;
    }

    // The path is only a key into the snapshot's files, never a path on
    // disk, so ".." or an encoded "/" can only miss.
    QString path = url.path(QUrl::FullyDecoded);
    if (path.startsWith(QLatin1Char('/')))
        path.remove(0, 1);
    if (path.isEmpty())
        path = snapshot->manifest.entry;

    QByteArray content;
    bool found = false;
    if (path == kApiScript) {
        content = m_apiScript;
        found = true;
    } else if (path == kWebChannelScript) {
        content = webChannelScript();
        found = !content.isEmpty();
    } else if (path == plugins::kThemeStyleSheet) {
        // Made now, so a page that loads it again after a change of
        // appearance gets the new colours.
        content = plugins::themeStyleSheet();
        found = true;
    } else if (path == plugins::kUiStyleSheet) {
        content = m_uiStyleSheet;
        found = !content.isEmpty();
    } else if (!path.startsWith(kReservedFolder)) {
        const auto it = snapshot->files.find(path);
        if (it != snapshot->files.end()) {
            content = it->second;
            found = true;
        }
    }
    if (!found) {
        job->fail(QWebEngineUrlRequestJob::UrlNotFound);
        return;
    }

    // The job owns the buffer, so it lives as long as the job reads it.
    auto *buffer = new QBuffer(job);
    buffer->setData(content);
    buffer->open(QIODevice::ReadOnly);
    QMultiMap<QByteArray, QByteArray> headers;
    headers.insert(QByteArrayLiteral("Content-Security-Policy"), plugins::contentSecurityPolicy());
    job->setAdditionalResponseHeaders(headers);
    job->reply(mimeTypeFor(path), buffer);
}

} // namespace mirantepages
