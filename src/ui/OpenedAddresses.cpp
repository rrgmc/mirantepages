#include "ui/OpenedAddresses.h"

#include <QApplication>
#include <QFileOpenEvent>

#include <utility>

namespace mirantepages {

namespace {

// How often waiting addresses check again whether a dialog has closed.
constexpr int kRetryMs = 250;

} // namespace

OpenedAddresses::OpenedAddresses(QObject *parent) : QObject(parent)
{
    // A menu, as a context menu, runs its own event loop too.
    m_busy = [] { return QApplication::activeModalWidget() != nullptr || QApplication::activePopupWidget() != nullptr; };
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &OpenedAddresses::deliver);
}

OpenedAddresses::~OpenedAddresses() = default;

QList<QUrl> OpenedAddresses::webAddresses(const QStringList &arguments)
{
    QList<QUrl> urls;
    for (const QString &argument : arguments) {
        // Other apps pass links with spaces and other characters that should
        // be encoded; they are kept.
        const QUrl url(argument, QUrl::TolerantMode);
        if (isWebAddress(url))
            urls << url;
    }
    return urls;
}

bool OpenedAddresses::isWebAddress(const QUrl &url)
{
    const QString scheme = url.scheme().toLower();
    return url.isValid() && (scheme == QLatin1String("http") || scheme == QLatin1String("https"))
        && !url.host().isEmpty();
}

void OpenedAddresses::add(const QList<QUrl> &urls)
{
    bool added = false;
    for (const QUrl &url : urls) {
        if (isWebAddress(url)) {
            m_pending << url;
            added = true;
        }
    }
    if (added)
        schedule(0);
}

QList<QUrl> OpenedAddresses::pending() const
{
    return m_pending;
}

void OpenedAddresses::setHandler(std::function<void(const QList<QUrl> &urls)> handler)
{
    m_handler = std::move(handler);
    if (!m_pending.isEmpty())
        schedule(0);
}

void OpenedAddresses::setBusy(std::function<bool()> busy)
{
    m_busy = std::move(busy);
}

bool OpenedAddresses::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::FileOpen) {
        const QUrl url = static_cast<QFileOpenEvent *>(event)->url();
        if (isWebAddress(url)) {
            add({url});
            return true;
        }
    }
    return QObject::eventFilter(watched, event);
}

void OpenedAddresses::schedule(int delayMs)
{
    // A shorter wait replaces a longer one; a running timer is otherwise kept.
    if (!m_timer.isActive() || m_timer.remainingTime() > delayMs)
        m_timer.start(delayMs);
}

void OpenedAddresses::deliver()
{
    if (m_pending.isEmpty() || !m_handler || m_delivering)
        return;
    if (m_busy && m_busy()) {
        schedule(kRetryMs);
        return;
    }
    const QList<QUrl> urls = std::exchange(m_pending, {});
    m_delivering = true;
    m_handler(urls);
    m_delivering = false;
    if (!m_pending.isEmpty())
        schedule(0);
}

} // namespace mirantepages
