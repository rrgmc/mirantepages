#include "host/NativeFraming.h"

#include <QJsonDocument>
#include <QJsonParseError>

#include <cstring>

namespace mirantepages::framing {

namespace {

constexpr qsizetype kLengthSize = sizeof(std::uint32_t);

// The length at the start of buffer, which holds at least kLengthSize bytes.
std::uint32_t lengthAt(const QByteArray &buffer)
{
    std::uint32_t length = 0;
    std::memcpy(&length, buffer.constData(), sizeof(length));
    return length;
}

} // namespace

QByteArray frameNative(const QByteArray &json)
{
    const auto length = static_cast<std::uint32_t>(json.size());
    QByteArray frame;
    frame.reserve(kLengthSize + json.size());
    frame.append(reinterpret_cast<const char *>(&length), kLengthSize);
    frame.append(json);
    return frame;
}

NativeDecoder::NativeDecoder(std::uint32_t maxSize) : m_maxSize(maxSize) {}

void NativeDecoder::append(const QByteArray &bytes)
{
    if (m_failed)
        return;
    m_buffer.append(bytes);
    // Fail as soon as the length is known, without waiting for next().
    if (m_buffer.size() >= kLengthSize && lengthAt(m_buffer) > m_maxSize) {
        m_failed = true;
        m_buffer.clear();
    }
}

bool NativeDecoder::next(QByteArray *message)
{
    if (m_failed || m_buffer.size() < kLengthSize)
        return false;
    const std::uint32_t length = lengthAt(m_buffer);
    if (length > m_maxSize) {
        m_failed = true;
        m_buffer.clear();
        return false;
    }
    const qsizetype total = kLengthSize + static_cast<qsizetype>(length);
    if (m_buffer.size() < total)
        return false;
    *message = m_buffer.mid(kLengthSize, length);
    m_buffer.remove(0, total);
    return true;
}

bool NativeDecoder::failed() const { return m_failed; }

QByteArray frameLine(const QByteArray &json)
{
    QByteArray line;
    line.reserve(json.size() + 1);
    line.append(json);
    line.append('\n');
    return line;
}

LineDecoder::LineDecoder(std::uint32_t maxSize) : m_maxSize(maxSize) {}

void LineDecoder::append(const QByteArray &bytes)
{
    if (m_failed)
        return;
    m_buffer.append(bytes);
    // A buffer above the limit without an end of line holds a line that is
    // too long. With one, next() checks the line's length.
    if (m_buffer.size() > static_cast<qsizetype>(m_maxSize) && !m_buffer.contains('\n')) {
        m_failed = true;
        m_buffer.clear();
    }
}

bool LineDecoder::next(QByteArray *line)
{
    if (m_failed)
        return false;
    const qsizetype end = m_buffer.indexOf('\n');
    if (end < 0) {
        if (m_buffer.size() > static_cast<qsizetype>(m_maxSize)) {
            m_failed = true;
            m_buffer.clear();
        }
        return false;
    }
    if (end > static_cast<qsizetype>(m_maxSize)) {
        m_failed = true;
        m_buffer.clear();
        return false;
    }
    *line = m_buffer.left(end);
    m_buffer.remove(0, end + 1);
    return true;
}

bool LineDecoder::failed() const { return m_failed; }

bool isJsonObject(const QByteArray &bytes)
{
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &error);
    return error.error == QJsonParseError::NoError && document.isObject();
}

} // namespace mirantepages::framing
