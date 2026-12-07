#include "host/StdioChannel.h"

// T0 stub: task T1 implements this file.

namespace mirantepages {

struct StdioChannel::Private {};

StdioChannel::StdioChannel(QObject *parent) : QObject(parent), d(std::make_unique<Private>()) {}
StdioChannel::~StdioChannel() = default;
void StdioChannel::start() {}
void StdioChannel::write(const QByteArray &) {}

} // namespace mirantepages
