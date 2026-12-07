// Tests the two framings: Chrome's 32-bit length in native byte order, with
// messages split across reads and several in one read, and the limit that
// fails for good; lines, with the same cases; and isJsonObject().
#include "host/NativeFraming.h"

#include <QTest>

#include <cstring>

using namespace mirantepages;
using namespace mirantepages::framing;

namespace {

QByteArray nativeLength(std::uint32_t length)
{
    QByteArray bytes(sizeof(length), Qt::Uninitialized);
    std::memcpy(bytes.data(), &length, sizeof(length));
    return bytes;
}

} // namespace

class TestNativeFraming : public QObject {
    Q_OBJECT
private slots:
    void frameHasTheLengthInNativeOrder()
    {
        const QByteArray json = R"({"type":"hello"})";
        const QByteArray frame = frameNative(json);
        QCOMPARE(frame.size(), json.size() + 4);
        std::uint32_t length = 0;
        std::memcpy(&length, frame.constData(), sizeof(length));
        QCOMPARE(length, static_cast<std::uint32_t>(json.size()));
        QCOMPARE(frame.mid(4), json);
        // The byte order is the computer's own.
#if Q_BYTE_ORDER == Q_LITTLE_ENDIAN
        QCOMPARE(frame.left(4), QByteArray("\x10\x00\x00\x00", 4));
#else
        QCOMPARE(frame.left(4), QByteArray("\x00\x00\x00\x10", 4));
#endif
    }

    void emptyMessage()
    {
        NativeDecoder decoder;
        decoder.append(frameNative(QByteArray()));
        QByteArray message("x");
        QVERIFY(decoder.next(&message));
        QVERIFY(message.isEmpty());
        QVERIFY(!decoder.next(&message));
    }

    void messageSplitAcrossReads()
    {
        const QByteArray json = R"({"type":"addItems","id":"ext-1"})";
        const QByteArray frame = frameNative(json);
        NativeDecoder decoder;
        QByteArray message;
        // One byte at a time: nothing until the last.
        for (int i = 0; i < frame.size() - 1; ++i) {
            decoder.append(frame.mid(i, 1));
            QVERIFY(!decoder.next(&message));
        }
        decoder.append(frame.right(1));
        QVERIFY(decoder.next(&message));
        QCOMPARE(message, json);
        QVERIFY(!decoder.next(&message));
        QVERIFY(!decoder.failed());
    }

    void severalMessagesInOneRead()
    {
        const QByteArray one = R"({"n":1})";
        const QByteArray two = R"({"n":2,"text":"two"})";
        const QByteArray three = R"({"n":3})";
        const QByteArray third = frameNative(three);
        NativeDecoder decoder;
        decoder.append(frameNative(one) + frameNative(two) + third.left(5));
        QByteArray message;
        QVERIFY(decoder.next(&message));
        QCOMPARE(message, one);
        QVERIFY(decoder.next(&message));
        QCOMPARE(message, two);
        QVERIFY(!decoder.next(&message));
        decoder.append(third.mid(5));
        QVERIFY(decoder.next(&message));
        QCOMPARE(message, three);
        QVERIFY(!decoder.next(&message));
    }

    void lengthAtTheLimitPasses()
    {
        NativeDecoder decoder(8);
        decoder.append(frameNative("12345678"));
        QByteArray message;
        QVERIFY(decoder.next(&message));
        QCOMPARE(message, QByteArray("12345678"));
        QVERIFY(!decoder.failed());
    }

    void lengthAboveTheLimitFailsForGood()
    {
        // The length alone is enough to fail.
        NativeDecoder first(8);
        first.append(nativeLength(9));
        QVERIFY(first.failed());

        // After a good message, which still comes out.
        NativeDecoder decoder(8);
        decoder.append(frameNative("{}") + nativeLength(9) + "123456789");
        QByteArray message;
        QVERIFY(decoder.next(&message));
        QCOMPARE(message, QByteArray("{}"));
        QVERIFY(!decoder.next(&message));
        QVERIFY(decoder.failed());
        // Nothing comes out any more.
        decoder.append(frameNative("{}"));
        QVERIFY(!decoder.next(&message));
        QVERIFY(decoder.failed());
    }

    void defaultLimitIsChromes()
    {
        NativeDecoder decoder;
        decoder.append(nativeLength(kMaxFromChrome));
        QVERIFY(!decoder.failed());
        NativeDecoder over;
        over.append(nativeLength(kMaxFromChrome + 1));
        QVERIFY(over.failed());
        QCOMPARE(kMaxFromChrome, 64u * 1024u * 1024u);
        QCOMPARE(kMaxToChrome, 1024u * 1024u);
    }

    void frameLineEndsWithNewline()
    {
        QCOMPARE(frameLine(R"({"a":1})"), QByteArray("{\"a\":1}\n"));
    }

    void linesSplitAndTogether()
    {
        LineDecoder decoder;
        QByteArray line;
        decoder.append(R"({"a":)");
        QVERIFY(!decoder.next(&line));
        decoder.append("1}\n{\"b\":2}\n{\"c\"");
        QVERIFY(decoder.next(&line));
        QCOMPARE(line, QByteArray(R"({"a":1})"));
        QVERIFY(decoder.next(&line));
        QCOMPARE(line, QByteArray(R"({"b":2})"));
        QVERIFY(!decoder.next(&line));
        decoder.append(":3}\n");
        QVERIFY(decoder.next(&line));
        QCOMPARE(line, QByteArray(R"({"c":3})"));
        QVERIFY(!decoder.next(&line));
        QVERIFY(!decoder.failed());
    }

    void emptyLine()
    {
        LineDecoder decoder;
        decoder.append("\n");
        QByteArray line("x");
        QVERIFY(decoder.next(&line));
        QVERIFY(line.isEmpty());
    }

    void lineAtTheLimitPasses()
    {
        LineDecoder decoder(4);
        decoder.append("1234\n");
        QByteArray line;
        QVERIFY(decoder.next(&line));
        QCOMPARE(line, QByteArray("1234"));
        QVERIFY(!decoder.failed());
    }

    void lineAboveTheLimitFailsForGood()
    {
        // Without its end yet.
        LineDecoder open(4);
        open.append("12345");
        QVERIFY(open.failed());
        QByteArray line;
        QVERIFY(!open.next(&line));
        open.append("\n{}\n");
        QVERIFY(!open.next(&line));

        // With its end, after a good line.
        LineDecoder ended(4);
        ended.append("ok\n12345\n");
        QVERIFY(ended.next(&line));
        QCOMPARE(line, QByteArray("ok"));
        QVERIFY(!ended.next(&line));
        QVERIFY(ended.failed());
    }

    void isJsonObject_data()
    {
        QTest::addColumn<QByteArray>("bytes");
        QTest::addColumn<bool>("expected");
        QTest::newRow("object") << QByteArray(R"({"type":"hello","id":"1"})") << true;
        QTest::newRow("empty object") << QByteArray("{}") << true;
        QTest::newRow("spaces") << QByteArray(" { \"a\" : [1, 2] } ") << true;
        QTest::newRow("array") << QByteArray("[1,2]") << false;
        QTest::newRow("string") << QByteArray("\"text\"") << false;
        QTest::newRow("number") << QByteArray("42") << false;
        QTest::newRow("empty") << QByteArray() << false;
        QTest::newRow("cut") << QByteArray(R"({"a":)") << false;
        QTest::newRow("trailing") << QByteArray(R"({"a":1} x)") << false;
        QTest::newRow("not json") << QByteArray("hello") << false;
    }

    void isJsonObject()
    {
        QFETCH(QByteArray, bytes);
        QFETCH(bool, expected);
        QCOMPARE(framing::isJsonObject(bytes), expected);
    }
};

QTEST_GUILESS_MAIN(TestNativeFraming)
#include "tst_native_framing.moc"
