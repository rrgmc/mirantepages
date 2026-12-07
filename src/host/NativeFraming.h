#pragma once

#include <QByteArray>

#include <cstdint>

// The two framings of the extension's messages. See
// docs/plans/m4-browser-extension.md#framing.
//
// Chrome and the host: each message is a 32-bit length in native byte order,
// then that many bytes of UTF-8 JSON. The host and the app: one compact JSON
// object per line, ended by "\n".
namespace mirantepages::framing {

// The most Chrome sends to a host, and the most a line from the app may hold.
inline constexpr std::uint32_t kMaxFromChrome = 64u * 1024u * 1024u;
inline constexpr std::uint32_t kMaxLine = 64u * 1024u * 1024u;
// The most a host may send to Chrome.
inline constexpr std::uint32_t kMaxToChrome = 1024u * 1024u;

// The length and the message, ready to write to Chrome.
QByteArray frameNative(const QByteArray &json);

// Takes bytes from Chrome as they come and gives whole messages. A length
// above the limit makes it fail for good, since the stream cannot be
// resynchronised.
class NativeDecoder {
public:
    explicit NativeDecoder(std::uint32_t maxSize = kMaxFromChrome);
    void append(const QByteArray &bytes);
    // Takes the next whole message into *message. False when there is none
    // yet, or after a failure.
    bool next(QByteArray *message);
    bool failed() const;

private:
    QByteArray m_buffer;
    std::uint32_t m_maxSize;
    bool m_failed = false;
};

// The message as one line: the bytes and "\n". json must be compact JSON,
// which holds no raw newline.
QByteArray frameLine(const QByteArray &json);

// Takes bytes from a socket as they come and gives whole lines, without the
// "\n". A line above the limit makes it fail for good.
class LineDecoder {
public:
    explicit LineDecoder(std::uint32_t maxSize = kMaxLine);
    void append(const QByteArray &bytes);
    bool next(QByteArray *line);
    bool failed() const;

private:
    QByteArray m_buffer;
    std::uint32_t m_maxSize;
    bool m_failed = false;
};

// True when bytes parse as a JSON object.
bool isJsonObject(const QByteArray &bytes);

} // namespace mirantepages::framing
