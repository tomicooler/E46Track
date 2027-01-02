#include <QtTest>

#include "model.h"
#include "slipangle.h"

class TestSlipAngle : public QObject {
  Q_OBJECT

private slots:
  void gatedBelowMinimumSpeed() {
    QCOMPARE(SlipAngle::calculate(90.0, 20.0, 0.0), 0.0);
    QCOMPARE(SlipAngle::calculate(90.0, 20.0, 14.9), 0.0);
    QCOMPARE(SlipAngle::calculate(0.0, 0.0, 100.0), 0.0);
  }

  void neutralCorneringGivesZeroSlip() {
    // At 72 km/h (20 m/s), L = 2.731 m, yaw = 20 deg/s:
    //   ackermann = (2.731 * 20) / 20 = 2.731 deg
    //   steering wheel (15.4:1) = 2.731 * 15.4 = 42.0574 deg
    const double neutralWheelDeg = 2.731 * 15.4;
    QVERIFY(qAbs(SlipAngle::calculate(neutralWheelDeg, 20.0, 72.0, 15.4)) <
            1e-6);
    // Symmetric right turn
    QVERIFY(qAbs(SlipAngle::calculate(-neutralWheelDeg, -20.0, 72.0, 15.4)) <
            1e-6);
  }

  void understeerIsPositiveInBothLeftAndRightTurns() {
    // 72 km/h (20 m/s), yaw = 20 deg/s -> ackermann = 2.731 deg
    // Front wheel steered 5.0 deg -> +2.269 deg understeer
    const double steerWheelDeg = 5.0 * 13.7; // Yellow/Purple tag rack
    const double leftUs = SlipAngle::calculate(steerWheelDeg, 20.0, 72.0, 13.7);
    const double rightUs =
        SlipAngle::calculate(-steerWheelDeg, -20.0, 72.0, 13.7);

    QVERIFY(qAbs(leftUs - 2.269) < 1e-3);
    QVERIFY(qAbs(rightUs - 2.269) < 1e-3);
  }

  void oversteerAndCountersteerAreNegativeInBothDirections() {
    // 72 km/h (20 m/s), yaw = 30 deg/s -> ackermann = 4.0965 deg
    // Front wheel only 1.5 deg -> -2.5965 deg oversteer
    const double leftOs =
        SlipAngle::calculate(1.5 * 14.5, 30.0, 72.0, 14.5);
    const double rightOs =
        SlipAngle::calculate(-1.5 * 14.5, -30.0, 72.0, 14.5);
    QVERIFY(qAbs(leftOs - (-2.5965)) < 1e-3);
    QVERIFY(qAbs(rightOs - (-2.5965)) < 1e-3);

    // Countersteering: car yawing left (+30 deg/s) while steering right (-2 deg)
    const double counterLeft =
        SlipAngle::calculate(-2.0 * 14.5, 30.0, 72.0, 14.5);
    const double counterRight =
        SlipAngle::calculate(2.0 * 14.5, -30.0, 72.0, 14.5);
    QVERIFY(qAbs(counterLeft - (-6.0965)) < 1e-3);
    QVERIFY(qAbs(counterRight - (-6.0965)) < 1e-3);
  }

  void modelUpdatesSlipAngleReactivelyAndClampsSteeringRatio() {
    Model model;
    QSignalSpy slipSpy(&model, &Model::slipAngleChanged);
    QSignalSpy ratioSpy(&model, &Model::steeringRatioChanged);

    QCOMPARE(model.steeringRatio(), SlipAngle::kDefaultSteeringRatio);
    QCOMPARE(model.slipAngle(), 0.0);

    model.setSteeringRatio(13.7);
    QCOMPARE(model.steeringRatio(), 13.7);
    QCOMPARE(ratioSpy.count(), 1);

    // Clamp extreme ratio values safely
    model.setSteeringRatio(1.0);
    QCOMPARE(model.steeringRatio(), SlipAngle::kMinSteeringRatio);
    model.setSteeringRatio(100.0);
    QCOMPARE(model.steeringRatio(), SlipAngle::kMaxSteeringRatio);
    model.setSteeringRatio(13.7);

    model.setSpeed(72.0);
    model.setYaw(20.0);
    model.setSteeringAngle(5.0 * 13.7);
    QVERIFY(slipSpy.count() >= 1);
    QVERIFY(qAbs(model.slipAngle() - 2.269) < 1e-3);
  }
};

QTEST_MAIN(TestSlipAngle)
#include "test_slipangle.moc"
