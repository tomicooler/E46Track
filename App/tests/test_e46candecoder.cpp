#include <QtTest>

#include "e46candecoder.h"

class TestE46CanDecoder : public QObject {
  Q_OBJECT

private slots:
  void decodesDme1Rpm() {
    // RPM = 3200 -> raw = 3200 * 6.4 = 20480 = 0x5000 (LE: 00 50)
    Model model;
    const CanFrame frame{E46CanDecoder::kIdDme1Rpm,
                         QByteArray::fromHex("0516005000000000")};
    QVERIFY(E46CanDecoder::decode(frame, model));
    QVERIFY(qAbs(model.rpm() - 3200.0) < 1e-6);

    // RPM = 8000 -> raw = 51200 = 0xC800 (LE: 00 C8)
    const CanFrame highRpm{E46CanDecoder::kIdDme1Rpm,
                           QByteArray::fromHex("051600c800000000")};
    QVERIFY(E46CanDecoder::decode(highRpm, model));
    QVERIFY(qAbs(model.rpm() - 8000.0) < 1e-6);
  }

  void decodesDme2ThrottleToVoltageScale() {
    Model model;
    // Closed throttle (0x00) -> 0.75 V
    QVERIFY(E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdDme2Throttle,
                 QByteArray::fromHex("0078000000000000")},
        model));
    QVERIFY(qAbs(model.throttle() - 0.75) < 1e-6);

    // Full throttle (0xFE = 254) -> 3.94 V
    QVERIFY(E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdDme2Throttle,
                 QByteArray::fromHex("0078000000fe0000")},
        model));
    QVERIFY(qAbs(model.throttle() - 3.94) < 1e-6);

    // Half throttle (0x7F = 127) -> midpoint (2.345 V)
    QVERIFY(E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdDme2Throttle,
                 QByteArray::fromHex("00780000007f0000")},
        model));
    QVERIFY(qAbs(model.throttle() - 2.345) < 1e-6);

    // 0xFF clamps to 3.94 V
    QVERIFY(E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdDme2Throttle,
                 QByteArray::fromHex("0078000000ff0000")},
        model));
    QVERIFY(qAbs(model.throttle() - 3.94) < 1e-6);
  }

  void decodesDme2BrakeSwitch() {
    Model model;
    // Brake released (B6 = 0x00)
    QVERIFY(E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdDme2Throttle,
                 QByteArray::fromHex("df4bb90500000000")},
        model));
    QVERIFY(qAbs(model.brake() - 0.0) < 1e-6);

    // Brake pressed (B6 = 0x01) -> 100.0
    QVERIFY(E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdDme2Throttle,
                 QByteArray::fromHex("df4bb905007f0100")},
        model));
    QVERIFY(qAbs(model.brake() - E46CanDecoder::kBrakeSwitchPressedBar) < 1e-6);
    QVERIFY(qAbs(model.throttle() - 2.345) < 1e-6);

    // Other switch bits set (e.g. kickdown bit 2 = 0x04) without bit 0 -> off
    QVERIFY(E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdDme2Throttle,
                 QByteArray::fromHex("df4bb90500000400")},
        model));
    QVERIFY(qAbs(model.brake() - 0.0) < 1e-6);

    // Bit 0 combined with other bits (0x05) -> pressed
    QVERIFY(E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdDme2Throttle,
                 QByteArray::fromHex("df4bb90500000500")},
        model));
    QVERIFY(qAbs(model.brake() - E46CanDecoder::kBrakeSwitchPressedBar) < 1e-6);
  }

  void decodesMk60Asc3Inertial() {
    Model model;

    // Exact neutral mid-scale (512 << 6 = 0x8000, LE: 00 80; B4 status bit 0)
    QVERIFY(E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdAsc3Inertial,
                 QByteArray::fromHex("008000ff01800008")},
        model));
    QVERIFY(qAbs(model.latg()) < 1e-6);
    QVERIFY(qAbs(model.yaw()) < 1e-6);

    // Real stationary E46 M3 frame: C0 82 00 FF 01 7F 00 08
    // B0..B1 = 0x82C0 -> (0x82C0 >> 6) - 512 = +11 -> +0.055 g
    // B4..B5 = 0x7F01 -> (0x7F01 >> 6) - 512 =  -4 -> -1.0 deg/s
    QVERIFY(E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdAsc3Inertial,
                 QByteArray::fromHex("c08200ff017f0008")},
        model));
    QVERIFY(qAbs(model.latg() - 0.055) < 1e-6);
    QVERIFY(qAbs(model.yaw() - (-1.0)) < 1e-6);

    // When MK60 inertial decoding is disabled, 0x1F3 must be ignored
    model.setLatg(0.5);
    model.setYaw(12.0);
    QVERIFY(!E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdAsc3Inertial,
                 QByteArray::fromHex("008000ff01800008")},
        model, false));
    QVERIFY(qAbs(model.latg() - 0.5) < 1e-6);
    QVERIFY(qAbs(model.yaw() - 12.0) < 1e-6);
  }

  void decodesFrontWheelSpeedAverageIgnoringRearWheelspin() {
    // FL = 100.0 km/h -> raw = 1600 = 0x0640 (with upper nibble flag 0xF0 -> 0xF6)
    // FR = 104.0 km/h -> raw = 1664 = 0x0680 (with upper nibble flag 0xA0 -> 0xA6)
    // RL / RR = 200.0 km/h (wheelspin!) -> must NOT affect front average (102.0)
    Model model;
    const CanFrame frame{E46CanDecoder::kIdAscWheelSpeeds,
                         QByteArray::fromHex("40f680a6800c800c")};
    QVERIFY(E46CanDecoder::decode(frame, model));
    QVERIFY(qAbs(model.speed() - 102.0) < 1e-6);

    // Real stationary E46 M3 MK60 frame: 09 60 09 00 09 00 09 00
    // (0x009 = 0.5625 km/h standstill floor must decode to 0.0 km/h)
    const CanFrame stationary{E46CanDecoder::kIdAscWheelSpeeds,
                              QByteArray::fromHex("0960090009000900")};
    QVERIFY(E46CanDecoder::decode(stationary, model));
    QVERIFY(qAbs(model.speed()) < 1e-6);
  }

  void decodesSteeringAngleSignMagnitude() {
    Model model;
    // +90.0 deg -> magnitude = 2000 = 0x07D0 (LE: d0 07)
    QVERIFY(E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdLwsSteeringAngle,
                 QByteArray::fromHex("d007000000000000")},
        model));
    QVERIFY(qAbs(model.steeringAngle() - 90.0) < 1e-6);

    // -90.0 deg -> bit 15 set: 0x87D0 (LE: d0 87)
    QVERIFY(E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdLwsSteeringAngle,
                 QByteArray::fromHex("d087000000000000")},
        model));
    QVERIFY(qAbs(model.steeringAngle() - (-90.0)) < 1e-6);

    // 0.0 deg
    QVERIFY(E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdLwsSteeringAngle,
                 QByteArray::fromHex("0000000000000000")},
        model));
    QVERIFY(qAbs(model.steeringAngle()) < 1e-6);
  }

  void ignoresUnknownIdsAndTruncatedPayloads() {
    Model model;
    QVERIFY(!E46CanDecoder::decode(
        CanFrame{0x153, QByteArray::fromHex("0000000000000000")}, model));
    QVERIFY(!E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdDme1Rpm, QByteArray::fromHex("0516")},
        model));
    QVERIFY(!E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdDme2Throttle, QByteArray::fromHex("007800")},
        model));
    QVERIFY(!E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdAscWheelSpeeds, QByteArray::fromHex("4006")},
        model));
    QVERIFY(!E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdLwsSteeringAngle, QByteArray::fromHex("d0")},
        model));
    QVERIFY(!E46CanDecoder::decode(
        CanFrame{E46CanDecoder::kIdAsc3Inertial, QByteArray::fromHex("c0")},
        model));
  }
};

QTEST_MAIN(TestE46CanDecoder)
#include "test_e46candecoder.moc"
