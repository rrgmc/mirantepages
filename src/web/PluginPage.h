#pragma once

#include <QString>
#include <QWebEnginePage>

class QWebEngineProfile;

namespace mirantepages {

// The page of a plugin: it cannot leave mirante-plugin://<id>/, opens no
// window, is denied every permission, and has WebRTC limited. See
// docs/research/plugin-system.md#pluginpage.
class PluginPage : public QWebEnginePage {
    Q_OBJECT
public:
    // logConsole: console messages reach the app's log, for debugging
    // folders only.
    PluginPage(QWebEngineProfile *profile, QString pluginId, bool logConsole, QObject *parent = nullptr);
    ~PluginPage() override;

    QString pluginId() const { return m_pluginId; }
    // mirante-plugin://<id>/, the entry.
    QUrl entryUrl() const;

protected:
    bool acceptNavigationRequest(const QUrl &url, NavigationType type, bool isMainFrame) override;
    QWebEnginePage *createWindow(WebWindowType type) override;   // nullptr
    void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel level, const QString &message, int lineNumber,
                                  const QString &sourceID) override;

private:
    QString m_pluginId;
    bool m_logConsole = false;
};

} // namespace mirantepages
