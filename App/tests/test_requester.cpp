#include <QtTest>

#include "requester.h"

class TestRequester : public QObject {
  Q_OBJECT

private slots:
  void disabledNeverRequests() {
    auto model = std::make_shared<Model>();
    Requester req(
        DS2Message(QByteArray::fromHex("12"), QByteArray::fromHex("0b13")),
        {std::make_shared<Speed>()}, model, 0, quint8{91});

    for (int i = 0; i < 10; ++i) {
      QVERIFY(!req.shouldRequest());
    }
  }

  void frequencyOneRequestsEveryCall() {
    auto model = std::make_shared<Model>();
    Requester req(
        DS2Message(QByteArray::fromHex("12"), QByteArray::fromHex("0b03")),
        {std::make_shared<RPM>()}, model, 1, quint8{36});

    for (int i = 0; i < 5; ++i) {
      QVERIFY(req.shouldRequest());
    }
  }

  void frequencyGreaterThanOneFiresFirstThenEveryNth() {
    auto model = std::make_shared<Model>();
    Requester req(
        DS2Message(QByteArray::fromHex("b829f1"), QByteArray::fromHex("2102")),
        {}, model, 3, quint8{12});

    QVERIFY(req.isEnabled());
    // Call 1: true, Call 2: false, Call 3: false, Call 4: true
    QVERIFY(req.shouldRequest());
    QVERIFY(!req.shouldRequest());
    QVERIFY(!req.shouldRequest());
    QVERIFY(req.shouldRequest());
    QVERIFY(!req.shouldRequest());

    // Changing frequency resets so the very next call fires immediately
    req.setFrequency(4);
    QVERIFY(req.shouldRequest());
    QVERIFY(!req.shouldRequest());
    QVERIFY(!req.shouldRequest());
    QVERIFY(!req.shouldRequest());
    QVERIFY(req.shouldRequest());
  }

  void negativeFrequencyTreatedAsDisabled() {
    auto model = std::make_shared<Model>();
    Requester req(
        DS2Message(QByteArray::fromHex("12"), QByteArray::fromHex("0b13")),
        {}, model, -5, quint8{91});

    QVERIFY(!req.isEnabled());
    QVERIFY(!req.shouldRequest());
    req.setFrequency(-1);
    QVERIFY(!req.isEnabled());
    QVERIFY(!req.shouldRequest());
  }

  void validatesExpectedResponseLength() {
    auto model = std::make_shared<Model>();
    Requester req(
        DS2Message(QByteArray::fromHex("12"), QByteArray::fromHex("0b03")),
        {std::make_shared<RPM>()}, model, 1, quint8{36});

    // Wrong length -> ignored
    DS2Message shortResp(QByteArray::fromHex("12"),
                         QByteArray::fromHex("a0035d"));
    req.processResponse(shortResp);
    QCOMPARE(model->rpm(), 0.0);

    // Exact length -> updates model
    DS2Parser parser;
    QByteArray raw = QByteArray::fromHex(
        "1227a0035d03660054043d00df66828b660a3a898181a6003600000000000000000000"
        "005d5b3a");
    auto validResp = parser.parse(raw);
    QVERIFY(validResp.has_value());
    req.processResponse(*validResp);
    QCOMPARE(model->rpm(), 861.0);
  }
};

QTEST_MAIN(TestRequester)
#include "test_requester.moc"
