#pragma once

#include <QByteArray>
#include <QObject>

#include <memory>

namespace mirantepages {

// Chrome's end of the native messaging host: standard input and output in
// the 32-bit length framing. It sets both to binary mode, reads standard
// input in a thread of its own with blocking reads, since Qt cannot watch a
// pipe on standard input on every system, and emits message() on the
// thread that made it. See docs/plans/m4-browser-extension.md#stdiochannel-and-main.
class StdioChannel : public QObject {
    Q_OBJECT
public:
    explicit StdioChannel(QObject *parent = nullptr);
    ~StdioChannel() override;   // stops reading; the thread may stay blocked in a read until the process ends

    void start();

public slots:
    // Frames one message and writes it to standard output, then flushes.
    void write(const QByteArray &json);

signals:
    void message(const QByteArray &json);
    // Standard input ended, or held a length above the limit.
    void closed();

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
