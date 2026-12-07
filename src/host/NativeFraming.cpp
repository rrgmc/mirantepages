#include "host/NativeFraming.h"

// T0 stub: task T1 implements this file.

namespace mirantepages::framing {

QByteArray frameNative(const QByteArray &) { return {}; }
NativeDecoder::NativeDecoder(std::uint32_t maxSize) : m_maxSize(maxSize) {}
void NativeDecoder::append(const QByteArray &) {}
bool NativeDecoder::next(QByteArray *) { return false; }
bool NativeDecoder::failed() const { return m_failed; }
QByteArray frameLine(const QByteArray &) { return {}; }
LineDecoder::LineDecoder(std::uint32_t maxSize) : m_maxSize(maxSize) {}
void LineDecoder::append(const QByteArray &) {}
bool LineDecoder::next(QByteArray *) { return false; }
bool LineDecoder::failed() const { return m_failed; }
bool isJsonObject(const QByteArray &) { return false; }

} // namespace mirantepages::framing
