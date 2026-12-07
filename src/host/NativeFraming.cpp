#include "host/NativeFraming.h"

#include <QJsonDocument>
#include <QJsonParseError>

// TEMP: lines only, so the server's tests run before task T1's framing is
// merged. The coordinator drops this commit.

namespace mirantepages::framing {

QByteArray frameNative(const QByteArray &) { return {}; }
NativeDecoder::NativeDecoder(std::uint32_t maxSize) : m_maxSize(maxSize) {}
void NativeDecoder::append(const QByteArray &) {}
bool NativeDecoder::next(QByteArray *) { return false; }
bool NativeDecoder::failed() const { return m_failed; }

QByteArray frameLine(const QByteArray &json) { return json + '\n'; }

LineDecoder::LineDecoder(std::uint32_t maxSize) : m_maxSize(maxSize) {}

void LineDecoder::append(const QByteArray &bytes)
{
    if (m_failed)
        return;
    m_buffer.append(bytes);
    const qsizetype end = m_buffer.indexOf('\n');
    const qsizetype pending = end < 0 ? m_buffer.size() : end;
    if (std::uint64_t(pending) > m_maxSize) {
        m_failed = true;
        m_buffer.clear();
    }
}

bool LineDecoder::next(QByteArray *line)
{
    if (m_failed)
        return false;
    const qsizetype end = m_buffer.indexOf('\n');
    if (end < 0)
        return false;
    *line = m_buffer.left(end);
    m_buffer.remove(0, end + 1);
    const qsizetype nextEnd = m_buffer.indexOf('\n');
    if (std::uint64_t(nextEnd < 0 ? m_buffer.size() : nextEnd) > m_maxSize) {
        m_failed = true;
        m_buffer.clear();
    }
    return true;
}

bool LineDecoder::failed() const { return m_failed; }

bool isJsonObject(const QByteArray &bytes)
{
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &error);
    return error.error == QJsonParseError::NoError && document.isObject();
}

} // namespace mirantepages::framing
