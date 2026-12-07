#include "bridge/BrowserOpener.h"

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
BrowserOpener::BrowserOpener(QObject *parent)
    : QObject(parent)
{
}

BrowserOpener::~BrowserOpener() = default;

int BrowserOpener::open(const QList<QUrl> &, const QString &, const QString &) { return 0; }

QString BrowserOpener::actionText() const { return tr("Open in Browser"); }

void BrowserOpener::setUrlHandler(std::function<bool(const QUrl &)> handler) { m_handler = std::move(handler); }

QList<QUrl> BrowserOpener::openable(const QList<QUrl> &) { return {}; }

} // namespace mirantepages
