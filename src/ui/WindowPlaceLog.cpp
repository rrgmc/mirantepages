#include "ui/WindowPlaceLog.h"

#include "platform/NativeWindowPlace.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QScreen>
#include <QStringList>
#include <QWidget>

namespace mirantepages {

namespace {

QString rectText(const QRect &rect)
{
    return QStringLiteral("(%1,%2 %3x%4)").arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height());
}

QString screenName(const QScreen *screen)
{
    return screen ? screen->name() : QStringLiteral("none");
}

} // namespace

WindowPlaceLog::WindowPlaceLog(const QString &path, QWidget *window, qint64 maxSize, QObject *parent)
    : QObject(parent), m_path(path), m_window(window), m_maxSize(maxSize)
{
    const QList<QScreen *> screens = QGuiApplication::screens();
    for (QScreen *screen : screens)
        watchScreen(screen);
    connect(qApp, &QGuiApplication::screenAdded, this, [this](QScreen *screen) {
        watchScreen(screen);
        record(QStringLiteral("screen added: ") + screenName(screen));
    });
    connect(qApp, &QGuiApplication::screenRemoved, this,
            [this](QScreen *screen) { record(QStringLiteral("screen removed: ") + screenName(screen)); });
    connect(qApp, &QGuiApplication::primaryScreenChanged, this,
            [this](QScreen *screen) { record(QStringLiteral("primary screen now: ") + screenName(screen)); });
}

void WindowPlaceLog::watchScreen(QScreen *screen)
{
    connect(screen, &QScreen::geometryChanged, this,
            [this, screen] { record(QStringLiteral("screen changed: ") + screenName(screen)); });
}

void WindowPlaceLog::record(const QString &event)
{
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    if (QFileInfo(m_path).size() > m_maxSize) {
        const QString old = m_path + QStringLiteral(".1");
        QFile::remove(old);
        QFile::rename(m_path, old);
    }
    QFile file(m_path);
    if (!file.open(QIODevice::Append | QIODevice::Text))
        return;
    const QString line = QDateTime::currentDateTime().toString(Qt::ISODateWithMs) + QLatin1Char(' ') + event
                         + QStringLiteral(" | ") + describe(m_window) + QLatin1Char('\n');
    file.write(line.toUtf8());
}

QString WindowPlaceLog::describe(QWidget *window)
{
    QStringList parts;
    if (window) {
        QString qt = QStringLiteral("window %1").arg(window->isVisible() ? QStringLiteral("shown")
                                                                         : QStringLiteral("hidden"));
        if (window->isMaximized())
            qt += QStringLiteral(" maximised");
        if (window->isMinimized())
            qt += QStringLiteral(" minimised");
        if (window->isFullScreen())
            qt += QStringLiteral(" full screen");
        qt += QStringLiteral(" geometry ") + rectText(window->geometry()) + QStringLiteral(" normal ")
              + rectText(window->normalGeometry()) + QStringLiteral(" on ") + screenName(window->screen());
        parts << qt;
        const QString native = platform::describeNativeWindowPlace(window);
        if (!native.isEmpty())
            parts << QStringLiteral("system ") + native;
    }
    QStringList screens;
    const QList<QScreen *> all = QGuiApplication::screens();
    for (const QScreen *screen : all) {
        QString text = screen->name() + QLatin1Char(' ') + rectText(screen->geometry());
        if (screen == QGuiApplication::primaryScreen())
            text += QStringLiteral(" primary");
        screens << text;
    }
    parts << QStringLiteral("screens ") + screens.join(QStringLiteral(", "));
    return parts.join(QStringLiteral(" | "));
}

} // namespace mirantepages
