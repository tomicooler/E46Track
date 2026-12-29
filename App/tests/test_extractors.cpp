#include <QtTest>

#include "ds2message.h"
#include "extractors.h"

namespace {

DS2Message parseHex(const char *hex) {
  DS2Parser parser;
  QByteArray raw = QByteArray::fromHex(hex);
  auto msg = parser.parse(raw);
  Q_ASSERT(msg.has_value());
  return *msg;
}

} // namespace

class TestExtractors : public QObject {
  Q_OBJECT

private slots:
  void rpmAndThrottleCapturedFrames() {
    Model model;
    RPM rpm;
    Throttle throttle;

    // RPM 861
    auto msgIdle = parseHex("1227a0035d03660054043d00df66828b660a3a898181a6003"
                            "600000000000000000000005d5b3a");
    rpm.update(msgIdle, model);
    throttle.update(msgIdle, model);
    QCOMPARE(model.rpm(), 861.0);
    QVERIFY(qAbs(model.throttle() - 0.75) < 0.01);

    // RPM 3307
    auto msgMid = parseHex("1227a00ceb036600b1024d007966808c6a0e3a888181a60081"
                           "0000000000000100000000635c35");
    rpm.update(msgMid, model);
    QCOMPARE(model.rpm(), 3307.0);

    // RPM 8167
    auto msgHigh = parseHex("1227a01fe7036606d1094d01e940848c5f2e3c888181a1087"
                            "100043b043300d000c100d3505be7");
    rpm.update(msgHigh, model);
    QCOMPARE(model.rpm(), 8167.0);

    // Throttle ~3.95 V (DKP 100%)
    auto msgWot = parseHex("1227a0000003b600000000000069858b65073a7b8181a60008"
                           "000440043303e803f603e8635c73");
    throttle.update(msgWot, model);
    QVERIFY(qAbs(model.throttle() - 3.9596) < 0.01);

    // Throttle ~2.17 V (DKP 54.7%)
    auto msgHalf = parseHex("1227a0000003b600000000000069858b65073a7c8181a6000"
                            "80001e201dd0223022f0223635ce0");
    throttle.update(msgHalf, model);
    QVERIFY(qAbs(model.throttle() - 2.1719) < 0.01);
  }

  void speedCapturedFrame() {
    Model model;
    Speed speed;
    auto msg = parseHex(
        "125ea00037037000000f730f560f740f7f0f500f9e0f7a0f7a012a012a012a012a012a"
        "012a000000007f3c7f1881a200000000000200000000000000000000fb050000000000"
        "0000000000000a23127200007276011330000000000000dc");
    speed.update(msg, model);
    QCOMPARE(model.speed(), 55.0);
  }

  void steeringAngleCapturedFrames() {
    Model model;
    SteeringAngle steering;

    auto msgPos = parseHex("b8f1290c6201f5010110dd8180810000b7");
    steering.update(msgPos, model);
    QVERIFY(qAbs(model.steeringAngle() - 184.365) < 0.001);

    auto msgNeg = parseHex("b8f1290c6201f501728000008091000018");
    steering.update(msgNeg, model);
    QVERIFY(qAbs(model.steeringAngle() - (-5.13)) < 0.001);
  }

  void brakeYawLatgCapturedFrames() {
    Model model;
    Brake brake;
    Yaw yaw;
    LatG latg;

    // Hard braking: 88.33 bar
    auto msgHardBrake = parseHex("b8f1290f6106ff00c4dc228122acfe46fff8126f");
    brake.update(msgHardBrake, model);
    QVERIFY(qAbs(model.brake() - 88.33) < 0.01);

    // Positive yaw & latG
    auto msgRight = parseHex("b8f1290f6106ff00c3dcffa5ff6533d501c3131f");
    brake.update(msgRight, model);
    yaw.update(msgRight, model);
    latg.update(msgRight, model);
    QVERIFY(qAbs(model.brake() - (-0.91)) < 0.01);
    QVERIFY(qAbs(model.yaw() - 37.81665) < 0.01);
    QVERIFY(qAbs(model.latg() - 0.451) < 0.01);

    // Negative yaw & latG
    auto msgLeft = parseHex("b8f1290f6106ff00c4dcffbaff65d296febb1322");
    brake.update(msgLeft, model);
    yaw.update(msgLeft, model);
    latg.update(msgLeft, model);
    QVERIFY(qAbs(model.brake() - (-0.70)) < 0.01);
    QVERIFY(qAbs(model.yaw() - (-33.134)) < 0.02);
    QVERIFY(qAbs(model.latg() - (-0.325)) < 0.01);
  }
};

QTEST_MAIN(TestExtractors)
#include "test_extractors.moc"
