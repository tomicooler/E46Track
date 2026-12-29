#include <QtTest>

#include "ds2message.h"

class TestDS2Message : public QObject {
  Q_OBJECT

private slots:
  void serializeDmeRequests() {
    DS2Message throttleRpm(QByteArray::fromHex("12"),
                           QByteArray::fromHex("0b03"));
    QCOMPARE(throttleRpm.serialized, QByteArray::fromHex("12050b031f"));
    QCOMPARE(throttleRpm.length, quint8{5});

    DS2Message speed(QByteArray::fromHex("12"), QByteArray::fromHex("0b13"));
    QCOMPARE(speed.serialized, QByteArray::fromHex("12050b130f"));
    QCOMPARE(speed.length, quint8{5});
  }

  void serializeDscRequests() {
    DS2Message offsets(QByteArray::fromHex("b829f1"),
                       QByteArray::fromHex("2102"));
    QCOMPARE(offsets.serialized, QByteArray::fromHex("b829f102210241"));
    QCOMPARE(offsets.length, quint8{2});

    DS2Message steering(QByteArray::fromHex("b829f1"),
                        QByteArray::fromHex("2201f5"));
    QCOMPARE(steering.serialized, QByteArray::fromHex("b829f1032201f5b5"));
    QCOMPARE(steering.length, quint8{3});

    DS2Message brakeYawLatg(QByteArray::fromHex("b829f1"),
                            QByteArray::fromHex("2106"));
    QCOMPARE(brakeYawLatg.serialized, QByteArray::fromHex("b829f102210645"));
    QCOMPARE(brakeYawLatg.length, quint8{2});
  }

  void parseDmeResponses() {
    DS2Parser parser;
    QByteArray buf = QByteArray::fromHex(
        "1227a01fe7036606d1094d01e940848c5f2e3c888181a1087100043b043300d000c100"
        "d3505be7");
    const auto msg = parser.parse(buf);
    QVERIFY(msg.has_value());
    QCOMPARE(msg->ecu, QByteArray::fromHex("12"));
    QCOMPARE(msg->data.size(), 36);
    QVERIFY(msg->data.startsWith(QByteArray::fromHex("a0")));
    QVERIFY(buf.isEmpty());
  }

  void parseDscResponses() {
    DS2Parser parser;
    QByteArray buf =
        QByteArray::fromHex("b8f1290f6106ff00c4dc228122acfe46fff8126f");
    const auto msg = parser.parse(buf);
    QVERIFY(msg.has_value());
    QCOMPARE(msg->ecu, QByteArray::fromHex("b8f129"));
    QCOMPARE(msg->data.size(), 15);
    QVERIFY(msg->data.startsWith(QByteArray::fromHex("6106")));
    QVERIFY(buf.isEmpty());
  }

  void parseFragmentedAndConcatenatedStream() {
    DS2Parser parser;
    const QByteArray echo = QByteArray::fromHex("b829f1032201f5b5");
    const QByteArray resp =
        QByteArray::fromHex("b8f1290c6201f5010110dd8180810000b7");
    const QByteArray stream = echo + resp;

    QByteArray buf;
    QList<DS2Message> parsed;
    for (int i = 0; i < stream.size(); ++i) {
      buf.append(stream.at(i));
      while (auto msg = parser.parse(buf)) {
        parsed.append(*msg);
      }
    }

    QCOMPARE(parsed.size(), 2);
    QCOMPARE(parsed.at(0).ecu, QByteArray::fromHex("b829f1"));
    QCOMPARE(parsed.at(0).data, QByteArray::fromHex("2201f5"));
    QCOMPARE(parsed.at(1).ecu, QByteArray::fromHex("b8f129"));
    QCOMPARE(parsed.at(1).data.size(), 12);
    QVERIFY(buf.isEmpty());
  }

  void rejectBadChecksum() {
    DS2Parser parser;
    QByteArray buf = QByteArray::fromHex("12050b031e"); // wrong checksum
    QVERIFY(!parser.parse(buf).has_value());
  }

  void preserveIncompleteFrames() {
    DS2Parser parser;
    QByteArray buf = QByteArray::fromHex("12050b");
    QVERIFY(!parser.parse(buf).has_value());
    QCOMPARE(buf, QByteArray::fromHex("12050b"));

    buf.append(QByteArray::fromHex("031f"));
    const auto msg = parser.parse(buf);
    QVERIFY(msg.has_value());
    QCOMPARE(msg->data, QByteArray::fromHex("0b03"));
  }
};

QTEST_MAIN(TestDS2Message)
#include "test_ds2message.moc"
