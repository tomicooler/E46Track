#include <QtTest>

#include "stncanprotocol.h"

class TestStnCanProtocol : public QObject {
  Q_OBJECT

private slots:
  void completesFullInitHandshakeAndStreamsFrames() {
    StnCanProtocol proto;
    QList<QByteArray> sent;
    QList<CanFrame> frames;
    QSignalSpy monitoringSpy(&proto, &StnCanProtocol::monitoringStarted);
    QSignalSpy errorSpy(&proto, &StnCanProtocol::errorOccurred);

    connect(&proto, &StnCanProtocol::sendRaw, this,
            [&sent](const QByteArray &raw) { sent.append(raw); });
    connect(&proto, &StnCanProtocol::frameReceived, this,
            [&frames](const CanFrame &f) { frames.append(f); });

    proto.start();
    QCOMPARE(proto.state(), StnCanProtocol::State::Initializing);
    QCOMPARE(sent.size(), 1);
    QCOMPARE(sent.last(), QByteArrayLiteral("ATWS\r"));

    // Drive every init command through '>' prompt responses
    const QList<QByteArray> expectedCommands = {
        "ATWS\r",         "ATE0\r",          "ATL0\r",
        "ATS0\r",         "ATH1\r",          "ATCAF0\r",
        "ATSP6\r",        "STFCP\r",         "STFAP 316,7FF\r",
        "STFAP 329,7FF\r", "STFAP 1F0,7FF\r", "STFAP 1F5,7FF\r",
        "STM\r",
    };

    for (int i = 0; i < expectedCommands.size() - 1; ++i) {
      QCOMPARE(sent.last(), expectedCommands.at(i));
      proto.processData(i == 0 ? QByteArrayLiteral("OBDLink LX r4.0\r\r>")
                               : QByteArrayLiteral("OK\r\r>"));
    }

    QCOMPARE(sent, expectedCommands);
    QCOMPARE(proto.state(), StnCanProtocol::State::Monitoring);
    QCOMPARE(monitoringSpy.count(), 1);
    QCOMPARE(errorSpy.count(), 0);

    // Stream compact ATS0 frames split across arbitrary chunks
    proto.processData(QByteArrayLiteral("316051600"));
    QCOMPARE(frames.size(), 0);
    proto.processData(
        QByteArrayLiteral("5000000000\r1F5 D0 07 00 00 00 00 00 00\r"));
    QCOMPARE(frames.size(), 2);
    QCOMPARE(frames.at(0).id, 0x316u);
    QCOMPARE(frames.at(0).data, QByteArray::fromHex("0516005000000000"));
    QCOMPARE(frames.at(1).id, 0x1F5u);
    QCOMPARE(frames.at(1).data, QByteArray::fromHex("d007000000000000"));

    // Clean stop sends '\r' to exit STM
    proto.stop();
    QCOMPARE(proto.state(), StnCanProtocol::State::Idle);
    QCOMPARE(sent.last(), QByteArrayLiteral("\r"));
  }

  void includesMk60InertialFilterWhenEnabledAndRestartsCleanly() {
    StnCanProtocol proto;
    QList<QByteArray> sent;
    connect(&proto, &StnCanProtocol::sendRaw, this,
            [&sent](const QByteArray &raw) { sent.append(raw); });

    QVERIFY(!proto.includeMk60Inertial());
    proto.setIncludeMk60Inertial(true);
    QVERIFY(proto.includeMk60Inertial());

    proto.start();
    const QList<QByteArray> expectedWithMk60 = {
        "ATWS\r",         "ATE0\r",          "ATL0\r",
        "ATS0\r",         "ATH1\r",          "ATCAF0\r",
        "ATSP6\r",        "STFCP\r",         "STFAP 316,7FF\r",
        "STFAP 329,7FF\r", "STFAP 1F0,7FF\r", "STFAP 1F5,7FF\r",
        "STFAP 1F3,7FF\r", "STM\r",
    };
    for (int i = 0; i < expectedWithMk60.size() - 1; ++i) {
      QCOMPARE(sent.last(), expectedWithMk60.at(i));
      proto.processData(QByteArrayLiteral("OK\r>"));
    }
    QCOMPARE(sent, expectedWithMk60);
    QCOMPARE(proto.state(), StnCanProtocol::State::Monitoring);

    // Toggling 0x1F3 off while Monitoring exits STM, waits for '>', then
    // re-runs the shorter filter handshake without 1F3.
    sent.clear();
    proto.setIncludeMk60Inertial(false);
    QCOMPARE(sent, QList<QByteArray>{"\r"});

    proto.processData(QByteArrayLiteral("STOPPED\r\r>"));
    QCOMPARE(proto.state(), StnCanProtocol::State::Initializing);
    QCOMPARE(sent.last(), QByteArrayLiteral("ATWS\r"));

    for (int i = 0; i < 12; ++i) {
      proto.processData(QByteArrayLiteral("OK\r>"));
    }
    QCOMPARE(proto.state(), StnCanProtocol::State::Monitoring);
    QVERIFY(!sent.contains(QByteArrayLiteral("STFAP 1F3,7FF\r")));
    QCOMPARE(sent.last(), QByteArrayLiteral("STM\r"));
  }

  void detectsNonStnAdapterRejectingStfcp() {
    StnCanProtocol proto;
    QSignalSpy errorSpy(&proto, &StnCanProtocol::errorOccurred);
    proto.start();

    // Advance past ATWS..ATSP6 (7 prompts) to reach STFCP
    for (int i = 0; i < 7; ++i) {
      proto.processData(QByteArrayLiteral("OK\r>"));
    }
    // Generic ELM327 clone returns '?' for STFCP
    proto.processData(QByteArrayLiteral("?\r\r>"));

    QCOMPARE(proto.state(), StnCanProtocol::State::Error);
    QCOMPARE(errorSpy.count(), 1);
  }

  void autoRestartsMonitorOnBufferFullPrompt() {
    StnCanProtocol proto;
    QList<QByteArray> sent;
    connect(&proto, &StnCanProtocol::sendRaw, this,
            [&sent](const QByteArray &raw) { sent.append(raw); });

    proto.start();
    for (int i = 0; i < 12; ++i) {
      proto.processData(QByteArrayLiteral("OK\r>"));
    }
    QCOMPARE(proto.state(), StnCanProtocol::State::Monitoring);
    const int sentBefore = sent.size();

    proto.processData(QByteArrayLiteral("BUFFER FULL\r>"));
    QCOMPARE(sent.size(), sentBefore + 1);
    QCOMPARE(sent.last(), QByteArrayLiteral("STM\r"));
    QCOMPARE(proto.state(), StnCanProtocol::State::Monitoring);
  }

  void emitsErrorOnInitTimeout() {
    StnCanProtocol proto;
    proto.setInitTimeoutMs(60);
    QSignalSpy errorSpy(&proto, &StnCanProtocol::errorOccurred);

    proto.start();
    QTRY_COMPARE_WITH_TIMEOUT(errorSpy.count(), 1, 500);
    QCOMPARE(proto.state(), StnCanProtocol::State::Error);
  }

  void parsesValidFramesAndIgnoresStatusLines() {
    QVERIFY(!StnCanProtocol::parseLine("SEARCHING...").has_value());
    QVERIFY(!StnCanProtocol::parseLine("NO DATA").has_value());
    QVERIFY(!StnCanProtocol::parseLine("STOPPED").has_value());
    QVERIFY(!StnCanProtocol::parseLine("OK").has_value());
    QVERIFY(!StnCanProtocol::parseLine("316").has_value());
    QVERIFY(!StnCanProtocol::parseLine("3160").has_value()); // odd payload nibble
    QVERIFY(!StnCanProtocol::parseLine("316ZZ00").has_value());

    const auto f = StnCanProtocol::parseLine("3290078000000FE0000");
    QVERIFY(f.has_value());
    QCOMPARE(f->id, 0x329u);
    QCOMPARE(f->data, QByteArray::fromHex("0078000000fe0000"));
  }
};

QTEST_MAIN(TestStnCanProtocol)
#include "test_stncanprotocol.moc"
