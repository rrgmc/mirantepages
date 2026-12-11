# M8 Plugins, phase 2: code plan

Phase 2 of the plugin system: plugins that reach the network through the app and keep secrets on each computer. The design is the [plugin system research](../research/plugin-system.md), its sections [fetch](../research/plugin-system.md#fetch), [secrets](../research/plugin-system.md#secrets) and [Phase 2: PluginNetwork and PluginSecrets](../research/plugin-system.md#phase-2-pluginnetwork-and-pluginsecrets), and decisions [0072](../decisions/0072-one-bridge-method-for-the-plugin-api.md), [0074](../decisions/0074-plugin-secrets-in-the-system-key-store.md), [0076](../decisions/0076-miniz-and-qtkeychain.md) and [0078](../decisions/0078-plugins-are-experimental-and-off-by-default.md). Phase 1 is [m7-plugins.md](m7-plugins.md). The checks by hand are in [m8-checks.md](m8-checks.md).

## Scope

In phase 2:

- the API call `fetch`, made by the app with `QNetworkAccessManager`, with every check of the research document: hosts, redirects, headers, methods, sizes, timeouts, and a queue of 4 requests per plugin;
- the API calls `secrets.get`, `secrets.set` and `secrets.remove`, kept in the system's key store through QtKeychain, per workspace and plugin;
- the permission check in `PluginBridge`, and the asynchronous replies of these calls;
- QtKeychain in the build, CI and the packages;
- **Forget Secrets** and the Uninstall check box in the Plugins dialog;
- a line in the install dialog for `fetch` without hosts.

Not in phase 2: `addItems`, badges, plugins without a tab, opening a `.mpplugin` file from the system. Plugins stay experimental and off by default ([decision 0078](../decisions/0078-plugins-are-experimental-and-off-by-default.md)). While they are off, no plugin page runs, so nothing in this plan reaches the network or the key store.

## Where this plan differs from the research document

The research document's Part 2 was written before phase 1 was built. Where they differ, this plan wins, and the research document points here.

| Research document | This plan | Why |
|---|---|---|
| `PluginNetwork::request(pluginId, hosts, method, url, headers, body, responseType, timeout)` checks and sends | The checks are pure functions in `mp_plugins`, [`PluginFetchRules`](#pluginfetchrules); `PluginNetwork` only sends, queues and follows redirects through them. | Every rule is tested without a network or a `QApplication`. `mp_plugins` links only Qt Core, which is enough. |
| Tests use a local HTTPS server with a test certificate, or test the checks apart | Both halves, without TLS: the rules are tested apart, and `PluginNetwork` is tested against a local plain-HTTP `QTcpServer`, through a `FetchPolicy` that only tests construct (scheme `http`, host `127.0.0.1`, one port). Production code has no way to build that policy from a manifest or the page. | A TLS server needs a working server-side backend on each system: Secure Transport on macOS and Schannel on Windows differ in what keys they load. Real HTTPS is a check by hand. |
| `responseType: "json"` gives a parsed body | The app sends the text, and `api.js` parses it with `JSON.parse`. Answers that are not JSON reject with `network` and the message "The answer is not valid JSON.". An empty body gives `null`. | `QJsonDocument` cannot hold a top-level number, string or `null`, which are valid JSON answers. The error codes of decision 0072 are a fixed set; `network` is the code for an answer the page cannot use. |
| Result `{status, headers, body}` | Adds `url`, the final address after redirects. | A plugin can tell where a redirect led. |
| Headers that cannot be set: `Cookie`, `Host`, `Origin`, `Referer`, `Content-Length`, `Connection`, `Transfer-Encoding`, `Proxy-*`, `Sec-*` | Also `Accept-Encoding`, `Keep-Alive`, `TE`, `Trailer`, `Upgrade` and `Expect`. Names must be HTTP tokens and values must have no CR, LF or NUL. At most 64 headers, each value at most 8,192 bytes. | `QNetworkAccessManager` decompresses only when it sets `Accept-Encoding` itself, and its decompression check guards only that case. The others belong to the connection, which `QNetworkAccessManager` manages. The bounds keep one call's input small. |
| At most 4 requests at a time per plugin; more wait in order | Also: at most 100 waiting per plugin; the 101st rejects with `rateLimited`. | The rate of 50 calls a second still lets slow requests pile up without end. |
| `timeoutMs` at most 30,000 | 1 to 30,000, else `badRequest`; it counts from when the request leaves the queue, across redirects, to the last byte. | Waiting in the queue is the app's doing, not the server's. `QNetworkRequest::setTransferTimeout()` measures only silence, so a `QTimer` per request measures the whole. |
| Redirects are followed within the hosts | As the fetch standard does: a 303, and a 301 or 302 after `POST`, become `GET` without a body; 307 and 308 keep the method and body. `Authorization` is dropped when a redirect leads to another host, even a listed one. `https` to `http` is refused with `hostNotAllowed`. | Plugin authors know these rules from the browser. A token for one host should not reach another. |
| `PluginSecrets` wraps QtKeychain jobs | `PluginSecrets` uses a `SecretStore` interface. `KeychainStore` implements it with QtKeychain; tests use `FakeSecretStore`, in memory. Jobs run one at a time, in order. | CI has no key store. One job at a time keeps the names index and the key store in step. |
| A secret's key is `<workspace id>/<plugin id>/<name>`, under the service `Mirante Pages plugins` | `<secrets id>/<workspace key>/<plugin id>/<name>`. The secrets id is a UUID kept in device settings, made on first use. The workspace key is the workspace id when it is a plain name, else `h-` and 16 hexadecimal digits of its SHA-1, the rule `ProfileManager` already uses for folders. | The key store belongs to the user account, but the names index is in the settings file. A second instance with `--settings`, the way checks act as a second computer, would otherwise read the first one's secrets without knowing their names. A workspace id is synced data and may hold `/`. |
| A workspace id that is not a plain name is hashed into the settings key | The same workspace key is used in the settings key and in the key store's key. | One rule for both. |
| Values are strings of at most 16 KB | At most 16,384 bytes in UTF-8. | A limit in bytes is what the key stores have. QtKeychain 0.18.0 stores up to 18,944 bytes on Windows, which leaves room for the DPAPI wrapping it adds above 2,560 bytes. |
| At most 32 secrets per plugin and workspace | The 33rd name of a plugin and workspace rejects with `tooLarge`. | The research document names the limit but not the code. |
| **Forget Secrets** is a button of a plugin's row | Plugins that are not installed but have kept secrets also get a row, "Not installed; secrets kept", where only **Forget Secrets** is enabled. | Uninstalling keeps secrets by default. Without such a row, they could never be forgotten afterwards. |
| The Uninstall check box | Shown only when the plugin has kept secrets on this computer. | A box that does nothing would confuse. |
| `PluginSecrets` learns the workspace | `PluginSecrets::setWorkspace(id)`, called by `MainWindow` where it calls `ProfileManager::setWorkspace()`. The bridge reads it once, when the page loads, as it reads `info`. | A page acts for the workspace it was opened in. |
| QtKeychain "at a pinned tag, built static, with `BUILD_WITH_QT6=ON`" | 0.18.0, by URL and SHA-256. From 0.17.0 Qt 6 is the default and the option is `BUILD_WITH_QT5`. The build also needs `BUILD_TRANSLATIONS=OFF` and the definition `QT6KEYCHAIN_STATIC_DEFINE`. See [QtKeychain](#qtkeychain). | The research document predates 0.17.0. |
| Add `libsecret-1-0` to the `.deb`'s dependencies | Kept: `CPACK_DEBIAN_PACKAGE_DEPENDS` names it in `cmake/MpInstall_linux.cmake`, and the release workflow checks that the `.deb` has it. | QtKeychain opens libsecret at run time with `QLibrary`, so `dpkg-shlibdeps` cannot find it. This plan first said it would; the milestone's review found it would not. |
| `PluginBridge(context, running, library)` | `PluginBridge(context, running, services)`, taking the whole `PluginServices`. | The bridge now needs the network and the secrets too. |

## QtKeychain

### Fetching and pinning

In `cmake/MpDependencies.cmake`, inside `mp_fetch_dependencies()` and before QHotkey, whose policy setting is for it alone:

```cmake
    # QtKeychain: plugin secrets in the system's key store, built static for
    # Qt 6. On Linux it needs libsecret-1-dev and pkg-config, and links Qt
    # DBus for KWallet. See docs/decisions/0074-plugin-secrets-in-the-system-key-store.md
    # and docs/decisions/0076-miniz-and-qtkeychain.md.
    set(BUILD_WITH_QT5 OFF)
    set(BUILD_TRANSLATIONS OFF)
    set(BUILD_TEST_APPLICATION OFF)
    set(BUILD_QTQUICK_DEMO OFF)
    set(LIBSECRET_SUPPORT ON)
    set(USE_CREDENTIAL_STORE ON)
    set(USE_COMPAT_NAMING_SCHEME OFF)
    FetchContent_Declare(qtkeychain
        URL https://github.com/frankosterfeld/qtkeychain/archive/refs/tags/0.18.0.tar.gz
        URL_HASH SHA256=837af59f2b950760a73eff81ccae817f7d3051183b447438dc610bb984a41691
        DOWNLOAD_EXTRACT_TIMESTAMP ON)
    FetchContent_MakeAvailable(qtkeychain)
    # Built static, its generated export header still marks the API
    # dllimport on Windows unless this is defined, for it and for us.
    target_compile_definitions(qt6keychain PUBLIC QT6KEYCHAIN_STATIC_DEFINE)
```

- **The version.** 0.18.0, released on 2026-11-10, the newest. It fixes a crash on a job deleted early and jobs that never finish on macOS, and adds the macOS data protection keychain, which it uses only for apps that have a keychain access group entitlement. Mirante Pages has none, so it keeps the file-based login keychain; nothing to set.
- **The hash.** The SHA-256 above is of the GitHub archive of the tag, taken on 2026-12-10. The skeleton's first configure proves it; if GitHub's archive changed, the coordinator stops and asks the user rather than updating it.
- **Options.** QtKeychain 0.18.0 requires CMake 3.16, so `option()` keeps the normal variables set above (policy CMP0077). `BUILD_SHARED_LIBS` and `BUILD_TESTING` are already `OFF` in the function's scope. `BUILD_TRANSLATIONS` is `OFF`: it would need Qt Linguist and install `.qm` files the app never loads. `USE_CREDENTIAL_STORE` keeps Windows Credential Manager; `USE_COMPAT_NAMING_SCHEME` stays off, since no secret was stored before. Linux backends are libsecret first, then KWallet over D-Bus; the plain-text store is used only with `setInsecureFallback(true)`, which the app never calls.
- **The static definition.** `generate_export_header` names it `QT6KEYCHAIN_STATIC_DEFINE`, after the target `qt6keychain`. The skeleton's Windows CI run proves it.
- **The target.** `qt6keychain`, with no alias. `src/web/CMakeLists.txt` adds it to `mp_web`'s `LIBS`. No CMake file tests the system: QtKeychain picks its sources per system itself.

### Build and CI

- **Linux packages for building.** `ci.yml` and `release.yml` add `libsecret-1-dev` and `pkg-config` to their `apt-get install` lines. `libsecret-1-dev` brings `libsecret-1-0` and GLib's development files, which the tests need at run time too.
- **`BUILDING.md`** adds the two packages to its `apt-get` line, and says that macOS and Windows need nothing new.
- **Qt modules.** On Linux, QtKeychain finds and links `Qt6::DBus`, which is part of `qtbase`, so [decision 0024](../decisions/0024-qt-from-qt-root-dir-and-modules-when-used.md)'s setup scripts need no change. The top `find_package` stays as it is: QtKeychain's own `find_package` asks for DBus.

### What each package carries

| System | Package | What changes |
|---|---|---|
| macOS | `.dmg` | Nothing new to carry: QtKeychain is static and links the system's Security and Foundation frameworks. The login keychain asks before it lets a differently signed build read an item. Developer ID builds keep one designated requirement across versions, so a release does not ask again after an update; ad-hoc signed builds from CI or a developer's computer may ask once per build. |
| Windows | setup | Nothing new: static, linking `crypt32` and `advapi32`, which are system libraries. Secrets show in Credential Manager under Windows Credentials. |
| Linux | `.deb` | `libsecret-1-0` is named by hand in `CPACK_DEBIAN_PACKAGE_DEPENDS`, since QtKeychain opens it at run time and `dpkg-shlibdeps` cannot see it; GLib comes through `dpkg-shlibdeps`, as Qt already needs it. `libQt6DBus.so.6` must be in `opt/mirantepages/lib`: `tools/check-package.py` adds it to its Linux list, so CI fails if Qt's deploy step leaves it out. `release.yml` checks, after `cpack`, that `dpkg-deb -f mirantepages_*_amd64.deb Depends` names `libsecret-1-0`. The AppArmor profile is unconfined, so D-Bus to the Secret Service is not blocked. |

On a Linux desktop without a Secret Service or KWallet, QtKeychain's jobs fail with `NoBackendAvailable`, and the calls reject with `unavailable`, as decision 0074 says.

### Tests and the key store

No automated test touches a real key store. `SecretStore` is an interface in a header; `KeychainStore` is its only production implementation and has no test of its own, since CI's macOS runner would show a keychain prompt and its Linux runner has no Secret Service. `FakeSecretStore`, header-only in `tests/support/`, implements it in memory, and can be told to answer `Unavailable`. `tests/support/*.cpp` are compiled with Qt Core only, which is why the fake is a header. The real store is a check by hand on each system.

## Order of work

Following Mirante's decision 0017, as in M7: the coordinator commits the skeleton, then agents own separate files.

1. **Skeleton** (coordinator, one commit): QtKeychain in `MpDependencies.cmake`, the CI, release and `BUILDING.md` package lines, `check-package.py`'s line; every new header with bodies that build; `workspaceKey()` moved to `mp_core`; the `DeviceSettings` secret methods implemented in full, since parts B and D need them; `FakeSecretStore`; the new `PluginServices` members. It must pass CI on the three systems before step 2, since QtKeychain is the riskiest part to build.
2. **In parallel**, each in its own worktree:
   - **A. Network:** `src/plugins/PluginFetchRules.cpp`, `src/web/PluginNetwork.cpp`, their tests.
   - **B. Secrets:** `src/web/KeychainStore.cpp`, `src/web/PluginSecrets.cpp`, their tests, and the tests of the `DeviceSettings` methods.
3. The coordinator merges A, then B, building and running the tests after each.
4. **In parallel:**
   - **C. Bridge:** `PluginBridge`, `PluginView`'s construction of it, `api.js`, the `bridge-probe` plugin, their tests.
   - **D. UI:** `PluginsDialog`, `PluginInstallDialog`, their tests.
5. The coordinator merges C, then D, wires `main.cpp` and `MainWindow`, adds the `net-check` plugin, and writes the docs.

## 1. Skeleton

### Headers

The declarations below are committed with bodies that build: functions return empty values, and classes do nothing.

- `src/plugins/PluginFetchRules.h`.
- `src/web/SecretStore.h` (the interface, header only), `KeychainStore.h`, `PluginSecrets.h`, `PluginNetwork.h`.
- `src/core/WorkspaceKey.h` and `.cpp`, implemented: `QString workspaceKey(const QString &workspaceId)`, the id when it matches `^[A-Za-z0-9_-]+$` or is empty, else `h-` and the first 16 hexadecimal digits of its SHA-1. `ProfileManager.cpp`'s `workspaceFolder()` and `isPlainName()` are replaced by it, unchanged in behaviour; `tst_profile_manager` keeps passing.
- `src/core/DeviceSettings.h` and `.cpp`: the methods of [device settings](#device-settings), implemented.
- `src/kinds/plugin/PluginServices.h`: `PluginNetwork *network = nullptr;` and `PluginSecrets *secrets = nullptr;`.
- `tests/support/FakeSecretStore.h`.

### Device settings

```
plugins/secretsId                                   a UUID, made on first use
plugins/secretNames/<workspace key>/<plugin id>     a string list of names, never values
```

```cpp
// Plugin secrets. See docs/plans/m8-plugins-network.md#pluginsecrets.
// The id that starts every key this settings file puts in the key store:
// a UUID without braces, made and saved on the first call.
QString pluginSecretsId();
// The names kept for a plugin in a workspace, in the order first set.
QStringList pluginSecretNames(const QString &workspaceKey, const QString &pluginId) const;
// An empty list removes the key, and the workspace's group when it is empty.
void setPluginSecretNames(const QString &workspaceKey, const QString &pluginId, const QStringList &names);
// The workspace keys that have names for a plugin.
QStringList pluginSecretWorkspaces(const QString &pluginId) const;
// The plugin ids that have names in any workspace, sorted.
QStringList pluginsWithSecretNames() const;
```

They take the workspace key, not the id, so the hashing lives in one place, `workspaceKey()`. `pluginSecretsId()` is not `const`, since it may write.

## A. Network

### `PluginFetchRules`

In `mp_plugins`, Qt Core only, `namespace mirantepages::plugins`. Every text for people goes through `detail::tr()`, as the other rules do.

```cpp
inline constexpr qint64 kMaxFetchBody = 10 * 1024 * 1024;     // a body sent, after base64 decoding
inline constexpr qint64 kMaxFetchAnswer = 10 * 1024 * 1024;   // an answer, after decompression
inline constexpr int kMaxFetchRedirects = 5;
inline constexpr int kMaxFetchTimeoutMs = 30000;
inline constexpr int kMaxFetchHeaders = 64;
inline constexpr int kMaxFetchHeaderValue = 8192;
inline constexpr int kMaxFetchUrl = 8192;
inline constexpr int kMaxFetchRunning = 4;                    // per plugin
inline constexpr int kMaxFetchWaiting = 100;                  // per plugin

// Where requests may go besides the manifest's hosts. Production uses the
// default; only tests make another, to reach a local plain-HTTP server.
struct FetchPolicy {
    QString scheme = QStringLiteral("https");
    int port = -1;   // -1: the scheme's default port only
};

struct FetchRequest {
    QUrl url;                                        // fragment removed
    QByteArray method;                               // upper case
    QList<std::pair<QByteArray, QByteArray>> headers;
    QByteArray body;
    bool hasBody = false;
    bool binaryAnswer = false;                       // responseType "arrayBuffer"
    int timeoutMs = kMaxFetchTimeoutMs;
};

struct FetchCheck {
    std::optional<FetchRequest> request;
    QString code;      // an API error code, empty when request is set
    QString message;   // for people
};

// The arguments of the bridge's fetch call, checked: url, method, headers,
// body or bodyBase64, responseType, timeoutMs.
FetchCheck checkFetch(const QJsonObject &args, const QStringList &hosts, const FetchPolicy &policy = {});
// Whether an address may be reached: the scheme and port of the policy, no
// user name or password, and a host in hosts, compared exactly in its
// encoded, lower-case form. Empty when it may; else the code and message.
FetchCheck checkTarget(const QUrl &url, const QStringList &hosts, const FetchPolicy &policy = {});
// The request to send after a redirect answer, by the fetch standard's
// rules, or hostNotAllowed for a target outside the hosts.
FetchCheck followRedirect(const FetchRequest &from, int status, const QUrl &location, const QStringList &hosts,
                          const FetchPolicy &policy = {});
```

Settled:

- **The address.** A string of at most 8,192 characters, parsed with `QUrl::StrictMode`. Not valid, with user information, or with another scheme than the policy's: `badRequest`, as the research document's error table has it. Another port than the policy's, or a host not listed: `hostNotAllowed`. An explicit `:443` counts as the default port. After a redirect, every refusal of `checkTarget`, a scheme included, is `hostNotAllowed`.
- **The host.** `url.host(QUrl::FullyEncoded).toLower()`, so a host in Unicode is compared in its ASCII form; manifest hosts are ASCII already. A trailing dot is not removed, so `api.example.com.` does not match.
- **The method.** One of `GET`, `HEAD`, `POST`, `PUT`, `PATCH`, `DELETE`, in any case, sent in upper case. Missing: `GET`.
- **Headers.** An object of string values; each name an HTTP token (RFC 9110's `tchar`), each value without CR, LF or NUL, at most 64 of them. The forbidden names of [the table above](#where-this-plan-differs-from-the-research-document), compared ignoring case, with `Proxy-` and `Sec-` as prefixes: `badRequest`. A name given twice in different case: `badRequest`.
- **The body.** `body` a string, sent as UTF-8, or `bodyBase64` a string, decoded with `QByteArray::fromBase64Encoding` and `AbortOnBase64DecodingErrors`; both, or a bad base64 text: `badRequest`. A body with `GET` or `HEAD`: `badRequest`. Over 10 MB once decoded: `tooLarge`. Without a `Content-Type` header, a string body gets `text/plain;charset=UTF-8` and a binary one `application/octet-stream`, as the browser's `fetch` does.
- **`responseType`.** `text`, `json` or `arrayBuffer`; missing: `text`. `json` is `text` for the app.
- **`timeoutMs`.** An integer from 1 to 30,000; missing: 30,000.
- **Redirects.** Only 301, 302, 303, 307 and 308 with a `Location` are followed; other 3xx answers, and those five without `Location`, resolve as they are. `location` is resolved against the current address, then checked with `checkTarget`. `Authorization` is dropped when the host changes. A redirect sets nothing else: no `Origin` or `Referer` exist to update.

### `PluginNetwork`

In `mp_web`.

```cpp
struct FetchAnswer {
    QString code, message;                         // empty code on success
    int status = 0;
    QUrl url;                                      // after redirects
    QList<std::pair<QByteArray, QByteArray>> headers;
    QByteArray body;
};

// fetch for plugin pages: one QNetworkAccessManager without cookies or
// cache, a queue per plugin, redirects followed through PluginFetchRules.
// See docs/plans/m8-plugins-network.md#pluginnetwork.
class PluginNetwork : public QObject {
    Q_OBJECT
public:
    // userAgent: the one plugin pages send.
    explicit PluginNetwork(QString userAgent, QObject *parent = nullptr);
    // Tests only: requests may go where policy allows besides https.
    PluginNetwork(QString userAgent, plugins::FetchPolicy policy, QObject *parent = nullptr);
    ~PluginNetwork() override;   // aborts every request; calls no callback

    const plugins::FetchPolicy &policy() const;

    // Queues request for pluginId; done is called once, later, unless owner
    // is destroyed or cancel(owner) is called first. hosts: the running
    // manifest's, for redirects.
    void fetch(const QString &pluginId, const QStringList &hosts, plugins::FetchRequest request, QObject *owner,
               std::function<void(const FetchAnswer &)> done);
    // Drops owner's waiting requests and aborts its running ones, without
    // calling their callbacks.
    void cancel(QObject *owner);

    int runningCount(const QString &pluginId) const;   // for tests
    int waitingCount(const QString &pluginId) const;   // for tests
};
```

Settled:

- **The manager.** One `QNetworkAccessManager`, owned. Each `QNetworkRequest` sets `RedirectPolicyAttribute` to `ManualRedirectPolicy`, `CookieLoadControlAttribute` and `CookieSaveControlAttribute` to `Manual`, `AuthenticationReuseAttribute` to `Manual`, `CacheLoadControlAttribute` to `AlwaysNetwork` and `CacheSaveControlAttribute` to `false`, and the user agent. No cache is set on the manager. `sslErrors` is never answered with `ignoreSslErrors()`: a certificate error is a `network` rejection, with the first error's text as the message.
- **The user agent.** `PluginProfiles` gains `QString userAgent() const`, the cleaned user agent it already gives plugin profiles; `main.cpp` passes it. The page may set `User-Agent` itself.
- **The queue.** Per plugin id: at most 4 running, the rest waiting in order. When 100 wait, `fetch` calls `done` with `rateLimited` on the next turn of the event loop. A finished, failed or cancelled request starts the next one waiting.
- **The timeout.** A single-shot `QTimer` per request starts when it leaves the queue and runs across redirects. When it fires, the reply is aborted and the answer is `timeout`.
- **Reading.** A `Content-Length` over 10 MB aborts with `tooLarge` as soon as the headers arrive (`metaDataChanged`). Otherwise `readyRead` appends to the body, and passing 10 MB aborts with `tooLarge`. Bytes counted are those `QNetworkReply` gives, after decompression.
- **The status.** From `HttpStatusCodeAttribute`. A reply with a status resolves with it, whatever `QNetworkReply::error()` says, so `404` resolves. A reply without one is `network`, with `errorString()` as the message. `OperationCanceledError` from the timeout or `tooLarge` is reported as those.
- **Redirects.** On a followed status, `followRedirect()` gives the next request, sent on the same slot of the queue; a sixth redirect is `network` "Too many redirects.".
- **Answer headers.** `rawHeaderPairs()`, names in lower case, repeated names joined with `, `, as the browser's `Headers.get()` does.
- **Owners.** `fetch` connects `owner`'s `destroyed` to `cancel(owner)` once per owner.

### Tests

| Executable | Checks |
|---|---|
| `plugins/tst_plugin_fetch_rules` | Every rule of `checkFetch` and `checkTarget` with its code: `http` refused with `badRequest` under the default policy; user information; ports 443, 8443 and none; Unicode and upper-case hosts; a trailing dot; each method in mixed case and an unknown one; each forbidden header and prefix, in any case; a bad header name and a value with CR LF; 64 and 65 headers; a value of 8,192 and 8,193 bytes; `body` and `bodyBase64` together; bad base64; a body with `GET`; a body of exactly 10 MB and one byte more; the default `Content-Type`s and a given one kept; `responseType` values; `timeoutMs` 0, 1, 30,000 and 30,001. `followRedirect`: each status's method and body; `Authorization` kept on the same host and dropped on another listed one; `https` to `http`; an unlisted host; a relative `Location`. |
| `web/tst_plugin_network` | Against a local `QTcpServer` speaking HTTP/1.1, under a test `FetchPolicy` for `http` and its port, with hosts `127.0.0.1` and `localhost`: a `GET` resolves with status, lower-case headers and body; a `404` resolves; headers and a binary body reach the server unchanged; `Set-Cookie` from one answer is not sent with the next; a redirect within the hosts is followed and `url` is the final address; a redirect to an unlisted host gives `hostNotAllowed`; six redirects give `network`; `Authorization` is dropped from `127.0.0.1` to `localhost`; a server that never answers gives `timeout` after `timeoutMs`; a `Content-Length` over 10 MB gives `tooLarge` before the body; a body over 10 MB without `Content-Length` gives `tooLarge`; six requests to a server that holds them open: only four arrive until one is answered, and the rest follow in order; the 101st waiting request gives `rateLimited`; `cancel(owner)` and destroying the owner call no callback and start the next waiting request; destroying `PluginNetwork` with requests running calls no callback. |

## B. Secrets

### `SecretStore` and `KeychainStore`

```cpp
// A key store of text values by key. done is always called later, never
// before the call returns. See docs/plans/m8-plugins-network.md#tests-and-the-key-store.
class SecretStore {
public:
    enum class Status { Ok, NotFound, Unavailable };
    struct Result {
        Status status = Status::Ok;
        QString value;     // read only
        QString detail;    // for the log, when Unavailable
    };
    using Done = std::function<void(const Result &)>;
    virtual ~SecretStore() = default;
    virtual void read(const QString &key, Done done) = 0;
    virtual void write(const QString &key, const QString &value, Done done) = 0;
    virtual void remove(const QString &key, Done done) = 0;   // NotFound when there was none
};

// The system's key store through QtKeychain, under one service name.
class KeychainStore : public SecretStore {
public:
    explicit KeychainStore(QString service);   // main.cpp: "Mirante Pages plugins"
    // read, write and remove as SecretStore
};
```

- Each call makes a `QKeychain::ReadPasswordJob`, `WritePasswordJob` or `DeletePasswordJob` with `setAutoDelete(true)`, `setInsecureFallback(false)` and `setKey(key)`, and connects `finished`. Text goes through `setTextData()` and `textData()`.
- Errors: `NoError` is `Ok`; `EntryNotFound` is `NotFound`; every other error is `Unavailable`, with `errorString()` as `detail`, which `PluginSecrets` logs with `qWarning` and never gives the page.
- `FakeSecretStore` in `tests/support/FakeSecretStore.h`: a `QHash` of values, `bool unavailable = false`, a count of calls, and replies posted with `QTimer::singleShot(0, …)`.

### `PluginSecrets`

In `mp_web`.

```cpp
struct SecretAnswer {
    QString code, message;            // empty code on success
    std::optional<QString> value;     // get: the value, or nullopt for none
};

// The secrets of plugin pages: checked, indexed in device settings, kept in
// a SecretStore. One store job at a time, in the order asked.
// See docs/plans/m8-plugins-network.md#pluginsecrets.
class PluginSecrets : public QObject {
    Q_OBJECT
public:
    PluginSecrets(SecretStore &store, DeviceSettings &settings, QObject *parent = nullptr);

    // The open workspace's id; empty when none is open. MainWindow sets it.
    void setWorkspace(const QString &workspaceId);
    QString workspace() const;

    // done is called once, later, unless owner is destroyed first. A job
    // already started still finishes, so the index stays right.
    void get(const QString &workspaceId, const QString &pluginId, const QString &name, QObject *owner,
             std::function<void(const SecretAnswer &)> done);
    void set(const QString &workspaceId, const QString &pluginId, const QString &name, const QString &value,
             QObject *owner, std::function<void(const SecretAnswer &)> done);
    void remove(const QString &workspaceId, const QString &pluginId, const QString &name, QObject *owner,
                std::function<void(const SecretAnswer &)> done);

    // From the index, without asking the store.
    bool hasSecrets(const QString &pluginId) const;   // in any workspace
    QStringList pluginsWithSecrets() const;
    // Removes every secret of pluginId in every workspace. done gets an
    // error for people, empty on success.
    void forget(const QString &pluginId, QObject *owner, std::function<void(const QString &error)> done);

signals:
    void changed();   // the index changed
};
```

Settled:

- **Checks**, before any job: an empty workspace id is `unavailable` "No workspace is open."; a name not matching `^[A-Za-z0-9_.-]{1,64}$`, or a value that is not a string, is `badRequest`; a value over 16,384 bytes in UTF-8 is `tooLarge`; setting a name that is new when 32 are kept is `tooLarge`.
- **Keys.** `<pluginSecretsId()>/<workspaceKey(workspaceId)>/<pluginId>/<name>`. Plugin ids and names hold no `/`, and the workspace key holds none, so keys cannot collide.
- **Order with the index.** `set` adds a new name to the index first, then writes; if the write fails, it takes the name out again. `remove` deletes from the store first, then from the index; `NotFound` counts as done. So a value never sits in the store without its name in the index, and **Forget Secrets** can always find it. `get` does not touch the index; `NotFound` gives `value` empty, which the bridge sends as `null`.
- **`forget`** goes through every workspace key of `pluginSecretWorkspaces(pluginId)` and every name in it, removing each from the store and then the index. The first `Unavailable` stops it, keeps the names left, and gives "The system's key store cannot be used now. Nothing more was forgotten." It runs in the same queue as the page's calls.
- **The queue** is one list of jobs for all plugins. A job whose owner is gone still runs; its answer is dropped.
- **Errors for the page.** `Unavailable` from the store is the code `unavailable` with the message "The system's key store cannot be used here."

### Tests

| Executable | Checks |
|---|---|
| `web/tst_plugin_secrets` | With `FakeSecretStore`: set, get and remove round-trip; `get` of a missing name gives none; two workspaces and two plugins are kept apart; a workspace id with `/` gets a hashed key; two `DeviceSettings` files on one store do not see each other's secrets; name rules; a value of 16,384 bytes and one of 16,385, also counted with characters outside ASCII; the 32nd and 33rd names, and setting an existing name when 32 are kept; an empty workspace id; the index holds names in order and never values; a store that is unavailable gives `unavailable` and leaves the index as before, for `set` and `remove`; `forget` removes every secret of a plugin in every workspace and leaves other plugins; `forget` with the store unavailable keeps the names; jobs run one at a time and in order; an owner destroyed before its answer gets no callback while the index is still right; `changed()` after index changes. |
| `core/tst_device_settings` | `pluginSecretsId()` is made once and stays; the names methods round-trip; an empty list removes the key and an empty workspace group; `pluginSecretWorkspaces()` and `pluginsWithSecretNames()`. |
| `core/tst_workspace_key` (new) | Plain ids kept, empty kept, others hashed to `h-` and 16 digits, the same value `ProfileManager` gave before. |

## C. Bridge

### `PluginBridge`

```cpp
PluginBridge(ItemContext &context, PluginSnapshotPtr running, const PluginServices &services,
             QObject *parent = nullptr);
```

- `knownMethods()` gains `fetch`, `secrets.get`, `secrets.set` and `secrets.remove`. `addItems` stays unknown.
- **The permission check**, after the method is known and before the arguments, the third step decision 0072 names: `fetch` needs `fetch` in the running manifest's `permissions`, and `secrets.*` need `secrets`; else `notPermitted` "This plugin did not ask for the fetch permission." with the permission's name. A table from method to permission keeps the check in one place, so a later method cannot skip it.
- **Services missing**, as in tests: `fetch` without `services.network`, or `secrets.*` without `services.secrets`, is `unavailable`.
- **`fetch`**: `plugins::checkFetch(args, manifest.hosts, network->policy())`; a refusal replies at once with its code. Then `network->fetch(pluginId, hosts, request, this, …)`. The answer becomes `{"status", "headers", "url"}` plus `"body"`, the body as UTF-8 text with replacement characters for bad bytes, or `"bodyBase64"` for `arrayBuffer`. `HEAD` gives an empty body.
- **`secrets.*`**: the workspace id is read once in the constructor from `services.secrets->workspace()`, as `info` is, so a page always acts for the workspace it opened in. `secrets.get` replies with the string or `null`.
- **Late answers.** The callbacks capture `QPointer<PluginBridge>` and do nothing once it is null or `close()` was called. `close()` also calls `network->cancel(this)`. The destructor does the same, so an unloaded page frees its slots in the queue.
- The rate check counts each of these calls once, as any call.

### `PluginView`

It passes its `PluginServices` to the bridge instead of the library. Nothing else changes: unloading already closes and deletes the bridge.

### `api.js`

- `fetch` sends `timeoutMs` only when given, so the app's default and checks apply. For `responseType: "json"`, it parses `res.body` with `JSON.parse`, gives `null` for an empty body, and rejects with code `network` and "The answer is not valid JSON." when parsing fails.
- The JSDoc of `fetch` and `secrets` loses "Not in this version: unknownMethod." and states the limits and codes of [the API](../research/plugin-system.md#the-api) and this plan.
- `addItems` keeps its "Not in this version" line.

### `bridge-probe`

Its manifest gains `"hosts": ["127.0.0.1"]` and `"permissions": ["fetch", "secrets"]`; `localhost` cannot be listed, since a manifest host needs a dot, so the cases with two hosts stay in `tst_plugin_network`. Its page gains functions that the tests call through `runJavaScript`, for `fetch` with each `responseType` and for the three secrets calls, reporting results as it does now. The phase 1 tests that use it do not depend on its permissions.

### Tests

| Executable | Checks |
|---|---|
| `kinds/tst_plugin_view` | With the `bridge-probe` plugin, a `PluginNetwork` under a test policy for a local server, and `PluginSecrets` over `FakeSecretStore`: `fetch` resolves with `text`, `json` and `arrayBuffer` bodies, bytes 0 to 255 round-trip through base64 both ways; a JSON answer that is not JSON rejects with `network`; a refused URL rejects with its code before any request reaches the server; `secrets.set`, `get` and `remove` round-trip, and `get` of a missing name gives `null`; a copy of the probe made in a temporary folder with its `permissions` removed gets `notPermitted` for `fetch` and for each `secrets.*` call; null services give `unavailable`; unloading the page while a request is held open by the server sends no reply, and the server sees the connection closed; the rate limit counts `fetch`. |

## D. UI

### `PluginsDialog`

```cpp
PluginsDialog(PluginLibrary &library, PluginSecrets *secrets, EntityActions *actions,
              std::function<void(const QUrl &)> openUntrustedUrl, QWidget *parent = nullptr);

// Replaceable for tests: a question with a check box. nullopt when
// cancelled, else whether the box was ticked.
void setConfirmWithCheck(std::function<std::optional<bool>(const QString &question, const QString &check)> confirm);

void forgetSecrets(const QString &id);   // as its button does
```

- `secrets` may be null, as in tests of phase 1: then **Forget Secrets…** is hidden and Uninstall never shows the box.
- **Forget Secrets…** beside **Uninstall…**, enabled when `secrets->hasSecrets(id)`. It asks "Forget the secrets that %1 keeps on this computer, for every workspace? It will ask for them again." and calls `forget()`; an error is shown with `inform`.
- **Rows for kept secrets.** For each id of `secrets->pluginsWithSecrets()` that has no `PluginEntry`, the plugin list adds a row with the id as its name and the state "Not installed; secrets kept". Only **Forget Secrets…** is enabled on it. Its name is the id, since nothing else is known on this computer; the workspace section may show a name for it, which is synced and not used here.
- **Uninstall…** with kept secrets asks through `confirmWithCheck`, with the check box "Also forget its secrets on this computer", off. Ticked: after `library.uninstall()` succeeds, `forget()` runs. Without kept secrets: the question of phase 1, unchanged.
- The dialog refreshes on `secrets->changed()` as on `library.changed()`.

### `PluginInstallDialog`

When the manifest asks for `fetch` and lists no host, a line under the hosts: "It asks for fetch but names no host, so it cannot reach any." The permissions list shows each permission with a short meaning: `fetch`, "requests to the hosts above, made by the app"; `secrets`, "values kept in this computer's key store". An update that adds a permission or host is marked as in phase 1.

### Where the dialog opens

Since [#51](https://github.com/rrgmc/mirantepages/pull/51), only `MainWindow::showPlugins()` makes a `PluginsDialog`: File > Plugins…, the notice bar and the placeholders all go through it. Settings has no **Plugins…** button, and "Turn on plugins" takes effect on OK. So `SettingsDialog` does not change, and the secrets reach the dialog only through `MainWindow`. Turning plugins off closes the dialog; a **Forget Secrets** still running then finishes, and its answer is dropped, as for any owner that is gone.

### Tests

| Executable | Checks |
|---|---|
| `ui/tst_plugins_dialog` | With `PluginSecrets` over `FakeSecretStore`: Forget Secrets is hidden without secrets service, disabled without kept secrets, and forgets after confirmation; a plugin with kept secrets that is not installed has its row with only Forget Secrets; Uninstall of a plugin without secrets asks the plain question; with secrets, the box off keeps them and on forgets them; a forget error is shown. |
| `ui/tst_dialogs` | `PluginInstallDialog`: the line for `fetch` without hosts, and none with hosts; the permission meanings. |

## 5. Wiring by the coordinator

### `main.cpp`

After `PluginProfiles`, both before the views and the window:

```cpp
mirantepages::KeychainStore keychain(QStringLiteral("Mirante Pages plugins"));
mirantepages::PluginSecrets pluginSecrets(keychain, settings);
mirantepages::PluginNetwork pluginNetwork(pluginProfiles.userAgent());
pluginServices.network = &pluginNetwork;
pluginServices.secrets = &pluginSecrets;
```

They are made whether plugins are on or off: they hold no thread and do nothing until a page calls them, and making them costs no key store access. The service name is not translated: it names entries in the key store, and must stay the same in every language.

`window.setPlugins(&pluginLibrary, &pluginSecrets)`.

### `MainWindow`

- `setPlugins(PluginLibrary *library, PluginSecrets *secrets)`, keeping the secrets for the Plugins dialog, which `showPlugins()` makes with them.
- Where it calls `d->web.profiles->setWorkspace(d->model.workspace().id)`, it also calls `secrets->setWorkspace(…)` with the same id, before any plugin tab loads. Closing the workspace sets it empty.

### The `net-check` plugin

`tests/data/plugins/net-check/`, version 1.0.0, for [the checks by hand](m8-checks.md). Hosts `api.github.com` and `avatars.githubusercontent.com`; permissions `fetch` and `secrets`. A page with one button per check, each showing the result or the error's `code`:

| Button | Call |
|---|---|
| Zen | `GET https://api.github.com/zen`, `text` |
| Rate limit | `GET https://api.github.com/rate_limit`, `json`, with `Authorization: Bearer <token>` when the `token` secret is set; shows `rate.limit` |
| Avatar | `GET https://avatars.githubusercontent.com/u/9919`, `arrayBuffer`, shown through a `blob:` image |
| Markdown | `POST https://api.github.com/markdown` with the JSON body `{"text": "**bold**"}`, `text` |
| Not found | `GET https://api.github.com/this-does-not-exist`: status 404 |
| Not listed | `GET https://example.com/`: `hostNotAllowed` |
| Redirect elsewhere | `GET https://api.github.com/repos/octocat/Hello-World/tarball`, which redirects to `codeload.github.com`: `hostNotAllowed` |
| Plain HTTP | `GET http://api.github.com/zen`: `badRequest` |
| Forbidden header | `GET https://api.github.com/zen` with `Cookie: a=b`: `badRequest` |
| Timeout | `GET https://api.github.com/zen` with `timeoutMs: 1`: `timeout` |
| Six at once | six `GET https://api.github.com/zen` together; all resolve |
| Token | a password field with Save, Remove, and a line "Token: set (N characters)" or "not set", read with `secrets.get`; the value itself is never shown |
| Large secret | `secrets.set("large", "x".repeat(16384))` then `get`, showing the length; then `"x".repeat(16385)`: `tooLarge` |

GitHub's unauthenticated limit, 60 requests an hour, is enough for the checks; a token raises it, which is how the Rate limit button shows that the header was sent.

### Docs and changelog

- `docs/plugins.md`: `fetch` and `secrets` for plugin authors, with their limits, the redirect rules, the `json` parsing, and an example from `net-check`.
- `docs/web-views.md`: `PluginNetwork`, and that plugin `fetch` uses no cookies, no cache, and the plugin profiles' user agent.
- `docs/data-model.md`: the device settings `plugins/secretsId` and `plugins/secretNames/…`, and the key store's service and key format.
- `docs/ui.md`: Forget Secrets, the rows for kept secrets, the Uninstall check box, the install dialog's line.
- `docs/architecture.md`: QtKeychain with the code from elsewhere; `PluginFetchRules`, `PluginNetwork`, `SecretStore`, `KeychainStore`, `PluginSecrets`, `WorkspaceKey`; the new tests.
- `BUILDING.md`: `libsecret-1-dev` and `pkg-config` on Linux.
- The research document's status: phase 2 built; its Part 2 points to this plan as well.
- `docs/roadmap.md`: M8's boxes.
- `changelog.d/m8-plugins-network.added.md`: "- Experimental plugins can make HTTPS requests to the hosts they name, and keep secrets in the system's key store."
- Decisions 0072, 0074 and 0076 stay Proposed until the user accepts them. This plan needs no new decision: its differences refine those decisions without changing them.

## Agents and effort

| Part | Effort | Why |
|---|---|---|
| Skeleton | coordinator | QtKeychain's build on three systems decides the rest |
| A. Network | high | untrusted input, redirects, the queue, timers and aborts |
| B. Secrets | high | the index and the store kept in step, an asynchronous queue |
| C. Bridge | high | asynchronous replies and page lifetimes, base64 both ways |
| D. UI | medium | dialogs specified here |
| Review of the milestone's diff | high | as CLAUDE.local.md says |

In the end the parts ran one after another, each in the milestone's worktree, not in parallel worktrees. The machine has no `ccache`, so each extra worktree meant a cold build, and builds run one at a time anyway.

## Found while building

Where the code differs from the sections above, the code is right, and these are why.

- **A connection error with a status** resolves as `network`, not with the status: a reply cut short mid-body has a status but an incomplete body. HTTP errors such as 404 and 500 still resolve with their status.
- **Body headers on redirects.** When a redirect turns a request into a `GET`, `Content-Type`, `Content-Encoding`, `Content-Language` and `Content-Location` are dropped with the body, as the fetch standard does.
- **`HEAD`** is sent with `QNetworkAccessManager::head()`, since a custom verb would wait for the body its `Content-Length` announces, and the early size check is skipped for it.
- **Base64 without padding**, such as `YQ`, is accepted: `QByteArray::fromBase64Encoding` with `AbortOnBase64DecodingErrors` allows it.
- **The 33rd name** is checked when the `set` job starts, not when `set` is called, so several calls made at once cannot all pass before any adds its name.
- **A store write that answers NotFound** is a failure, answered `unavailable`.
- **libsecret is opened at run time.** QtKeychain loads `libsecret-1` with `QLibrary` and calls none of it directly, so with `--as-needed` the app has no link to it, and `dpkg-shlibdeps` cannot add it. `cmake/MpInstall_linux.cmake` names it in `CPACK_DEBIAN_PACKAGE_DEPENDS`.
- **Secret names are not case-sensitive**: Windows Credential Manager compares keys without case, so names are stored and compared in lower case on every system.
- **A transfer error after the status**, such as a body that fails to decompress, rejects with `network` when the status is below 400, as a connection error does.
- **Header values** may hold no control character except tab: Qt drops such a header without an error.
- **A refused local connection** never finishes a `QNetworkAccessManager` request on macOS with Qt 6.10.3; see [bugs in external libraries](../external-bugs.md#qt-network-a-refused-connection-never-finishes-a-qnetworkaccessmanager-request-on-macos). The request's own timer ends it with `timeout`.
- **`isPlainName()`** used `^…$`, where `$` also matches before a final newline, so an id ending in a newline counted as plain. `workspaceKey()` now uses an anchored pattern, so such an id is hashed. No real workspace id has a newline.

## Open questions for the user

1. **The secrets id.** This plan puts a UUID from device settings in every key, so a second instance with its own `--settings` file has its own secrets, as a second computer would. The cost: deleting the settings file leaves that file's secrets in the key store, unreachable, until removed by hand in the system's key store app. The alternative is keys without it, as the research document has them, where two instances on one computer share secrets but only the one that set a name can forget it.
2. **QtKeychain 0.18.0** is a month old. 0.17.0 is five months old but lacks the fix for a crash on a job deleted early. This plan takes 0.18.0.
3. **Rows for kept secrets** of plugins that are not installed: this plan adds them to the Plugins dialog. The alternative is to forget secrets always on Uninstall, which removes the check box but means reinstalling asks for tokens again.
