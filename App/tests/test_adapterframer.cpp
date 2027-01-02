#include <QtTest>

#include "adapterframer.h"

class TestAdapterFramer : public QObject {
  Q_OBJECT

private slots:
  void rawKlinePassesPayloadThroughUnchanged() {
    const QByteArray payload = QByteArray::fromHex("12050b031f");
    QCOMPARE(AdapterFramer::frame(AdapterFramer::RawKline, payload), payload);
    const QByteArray atCmd = QByteArrayLiteral("ATSP6\r");
    QCOMPARE(AdapterFramer::frame(AdapterFramer::StnPtCan, atCmd), atCmd);
  }

  void deepObdKlineMatchesCanAdapterElmWireFormat() {
    // Verify exact 10-byte CanAdapterElm K-Line header + payload + sum8:
    //   00 02 = K-Line telegram
    //   12 c0 = 9600 / 2 baud
    //   21    = KLINEF1_NO_ECHO | KLINEF1_PARITY_EVEN (8E1)
    //   00 00 = flags2, interbyte
    //   3c    = 60 ms timeout
    //   00 05 = 16-bit big-endian payload length (5 bytes)
    const QByteArray dmeReq = QByteArray::fromHex("12050b031f");
    const QByteArray framed =
        AdapterFramer::frame(AdapterFramer::DeepObdKline, dmeReq);

    QCOMPARE(framed.size(), 10 + dmeReq.size() + 1);
    QVERIFY(framed.startsWith(QByteArray::fromHex("000212c02100003c0005")));
    QCOMPARE(framed.mid(10, dmeReq.size()), dmeReq);

    char expectedSum = 0;
    for (int i = 0; i < framed.size() - 1; ++i) {
      expectedSum += framed.at(i);
    }
    QCOMPARE(framed.at(framed.size() - 1), expectedSum);
  }

  void deepObdKlineEncodes16BitLength() {
    const QByteArray largePayload(300, '\x55');
    const QByteArray framed =
        AdapterFramer::frame(AdapterFramer::DeepObdKline, largePayload);

    QCOMPARE(framed.size(), 10 + 300 + 1);
    // 300 = 0x012C
    QCOMPARE(static_cast<quint8>(framed.at(8)), quint8{0x01});
    QCOMPARE(static_cast<quint8>(framed.at(9)), quint8{0x2C});
  }

  void fromIntDefaultsUnknownToDeepObdKline() {
    QCOMPARE(AdapterFramer::fromInt(0), AdapterFramer::RawKline);
    QCOMPARE(AdapterFramer::fromInt(1), AdapterFramer::DeepObdKline);
    QCOMPARE(AdapterFramer::fromInt(2), AdapterFramer::StnPtCan);
    QCOMPARE(AdapterFramer::fromInt(99), AdapterFramer::DeepObdKline);
  }
};

QTEST_MAIN(TestAdapterFramer)
#include "test_adapterframer.moc"
