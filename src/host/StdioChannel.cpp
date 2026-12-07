#include "host/StdioChannel.h"

#include "host/NativeFraming.h"
#include "platform/base/BinaryStdio.h"

#include <QMetaObject>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>

namespace mirantepages {

namespace {

// What the reading thread and the channel share. The thread holds it after
// the channel is gone, so it stays until both are done with it.
struct Shared {
    std::mutex mutex;
    StdioChannel *channel = nullptr;   // null once the channel is gone
};

// Reads exactly size bytes from standard input. False at the end of input
// or on an error. std::fread returns once it has size bytes, without
// waiting for more, so a message is handed on as soon as it is whole.
bool readExactly(char *data, std::size_t size)
{
    return std::fread(data, 1, size, stdin) == size;
}

void post(const std::shared_ptr<Shared> &shared, const QByteArray &message, bool closed)
{
    const std::lock_guard<std::mutex> lock(shared->mutex);
    StdioChannel *channel = shared->channel;
    if (!channel)
        return;
    // Queued to the channel's thread; dropped if the channel is deleted
    // before it runs.
    QMetaObject::invokeMethod(
        channel,
        [channel, message, closed] {
            if (closed)
                emit channel->closed();
            else
                emit channel->message(message);
        },
        Qt::QueuedConnection);
}

void readLoop(const std::shared_ptr<Shared> &shared)
{
    constexpr std::size_t kChunk = 64 * 1024;
    framing::NativeDecoder decoder;
    char header[sizeof(std::uint32_t)];
    QByteArray chunk(static_cast<qsizetype>(kChunk), Qt::Uninitialized);
    for (;;) {
        if (!readExactly(header, sizeof(header)))
            break;
        decoder.append(QByteArray(header, sizeof(header)));
        if (decoder.failed())
            break;
        std::uint32_t length = 0;
        std::memcpy(&length, header, sizeof(length));
        bool whole = true;
        while (length > 0) {
            const std::size_t size = std::min<std::size_t>(length, kChunk);
            if (!readExactly(chunk.data(), size)) {
                whole = false;
                break;
            }
            decoder.append(QByteArray(chunk.constData(), static_cast<qsizetype>(size)));
            length -= static_cast<std::uint32_t>(size);
        }
        if (!whole)
            break;
        QByteArray message;
        while (decoder.next(&message))
            post(shared, message, false);
    }
    post(shared, {}, true);
}

} // namespace

struct StdioChannel::Private {
    std::shared_ptr<Shared> shared = std::make_shared<Shared>();
    bool started = false;
};

StdioChannel::StdioChannel(QObject *parent) : QObject(parent), d(std::make_unique<Private>())
{
    platform::setBinaryStdio();
    d->shared->channel = this;
}

StdioChannel::~StdioChannel()
{
    const std::lock_guard<std::mutex> lock(d->shared->mutex);
    d->shared->channel = nullptr;
}

void StdioChannel::start()
{
    if (d->started)
        return;
    d->started = true;
    // Detached: a blocking read cannot be stopped, and the thread ends with
    // standard input or with the process.
    std::thread([shared = d->shared] { readLoop(shared); }).detach();
}

void StdioChannel::write(const QByteArray &json)
{
    const QByteArray frame = framing::frameNative(json);
    std::fwrite(frame.constData(), 1, static_cast<std::size_t>(frame.size()), stdout);
    std::fflush(stdout);
}

} // namespace mirantepages
