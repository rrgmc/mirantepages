#include "host/HostRelay.h"

// T0 stub: task T1 implements this file.

namespace mirantepages {

struct HostRelay::Private {};

HostRelay::HostRelay(const QString &, QObject *parent) : QObject(parent), d(std::make_unique<Private>()) {}
HostRelay::~HostRelay() = default;
void HostRelay::setLauncher(std::function<bool()>) {}
void HostRelay::setRetryInterval(int) {}
void HostRelay::setStartPollInterval(int) {}
void HostRelay::setStartTimeout(int) {}
void HostRelay::start() {}
bool HostRelay::isConnected() const { return false; }
void HostRelay::fromChrome(const QByteArray &) {}

} // namespace mirantepages
