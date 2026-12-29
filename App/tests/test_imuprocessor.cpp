#include <QtTest>

#include <cmath>

#include "imuprocessor.h"
#include "slipangle.h"

namespace {

constexpr double kG = ImuProcessor::kStandardGravity;

void calibrateWith(ImuProcessor &imu, const ImuProcessor::Vec3 &accel,
                   const ImuProcessor::Vec3 &gyroBias = {0.0, 0.0, 0.0}) {
  imu.startCalibration();
  for (int i = 0; i < ImuProcessor::kCalibrationSamples; ++i) {
    QVERIFY(!imu.processAccelerometer(accel));
    QVERIFY(!imu.processGyroscope(gyroBias));
  }
  QVERIFY(imu.isCalibrated());
  QVERIFY(!imu.isCalibrating());
}

} // namespace

class TestImuProcessor : public QObject {
  Q_OBJECT

private slots:
  void uprightPortraitFacingDriverLeftAndRightTurn() {
    ImuProcessor imu;
    imu.setMountOrientation(ImuProcessor::FacingDriver);

    // Upright portrait facing driver: +Y = up, +Z = rear, -X = left.
    // Include realistic gyro zero-rate bias (+0.4, -0.8, +0.2 deg/s).
    const ImuProcessor::Vec3 bias{0.4, -0.8, 0.2};
    calibrateWith(imu, {0.0, kG, 0.0}, bias);

    // Left turn: +35 deg/s around +Y, +0.6 g centripetal acceleration toward -X
    QVERIFY(imu.processGyroscope({bias.x, bias.y + 35.0, bias.z}));
    QVERIFY(imu.processAccelerometer({-0.6 * kG, kG, 0.0}));
    QVERIFY(qAbs(imu.yawRateDegPerSec() - 35.0) < 1e-6);
    QVERIFY(qAbs(imu.latG() - 0.6) < 1e-6);

    // Right turn (steady state after filter converges): -25 deg/s, -0.5 g
    for (int i = 0; i < 40; ++i) {
      imu.processGyroscope({bias.x, bias.y - 25.0, bias.z});
      imu.processAccelerometer({+0.5 * kG, kG, 0.0});
    }
    QVERIFY(qAbs(imu.yawRateDegPerSec() - (-25.0)) < 1e-3);
    QVERIFY(qAbs(imu.latG() - (-0.5)) < 1e-3);
  }

  void landscapeFacingDriverMatchesPortraitAutomatically() {
    ImuProcessor imu;
    imu.setMountOrientation(ImuProcessor::FacingDriver);

    // Landscape (rotated 90 deg CCW, screen still facing driver):
    // +X = up, +Y = car's left, +Z = rear.
    calibrateWith(imu, {kG, 0.0, 0.0});

    // Left turn: +30 deg/s around +X, +0.75 g along +Y (left)
    QVERIFY(imu.processGyroscope({30.0, 0.0, 0.0}));
    QVERIFY(imu.processAccelerometer({kG, 0.75 * kG, 0.0}));
    QVERIFY(qAbs(imu.yawRateDegPerSec() - 30.0) < 1e-6);
    QVERIFY(qAbs(imu.latG() - 0.75) < 1e-6);
  }

  void tiltedWindshieldMountCancelsGravityAndPitch() {
    ImuProcessor imu;
    imu.setMountOrientation(ImuProcessor::FacingDriver);

    // Phone tilted 30 degrees back toward driver (screen still facing driver):
    // up vector = (0, cos 30, sin 30), car left = (-1, 0, 0).
    const double rad = 30.0 * M_PI / 180.0;
    const double c = std::cos(rad);
    const double s = std::sin(rad);
    calibrateWith(imu, {0.0, kG * c, kG * s});

    // Stationary on tilted mount -> 0 yaw, 0 latG
    QVERIFY(imu.processGyroscope({0.0, 0.0, 0.0}));
    QVERIFY(imu.processAccelerometer({0.0, kG * c, kG * s}));
    QVERIFY(qAbs(imu.yawRateDegPerSec()) < 1e-6);
    QVERIFY(qAbs(imu.latG()) < 1e-6);

    // Pure left yaw of +40 deg/s around vertical up axis projects onto both Y & Z
    QVERIFY(imu.processGyroscope({0.0, 40.0 * c, 40.0 * s}));
    // +0.8 g left turn (along -X) + 0.5 g longitudinal braking (along -rear)
    // Pure longitudinal accel must NOT bleed into lateral G!
    QVERIFY(imu.processAccelerometer({-0.8 * kG, kG * c - 0.5 * kG * s,
                                      kG * s + 0.5 * kG * c}));
    for (int i = 0; i < 40; ++i) {
      imu.processGyroscope({0.0, 40.0 * c, 40.0 * s});
      imu.processAccelerometer({-0.8 * kG, kG * c - 0.5 * kG * s,
                                kG * s + 0.5 * kG * c});
    }
    QVERIFY(qAbs(imu.yawRateDegPerSec() - 40.0) < 1e-3);
    QVERIFY(qAbs(imu.latG() - 0.8) < 1e-3);
  }

  void flatScreenUpMountProducesCorrectSigns() {
    ImuProcessor imu;
    imu.setMountOrientation(ImuProcessor::FlatScreenUp);

    // Phone flat screen-up, top (+Y) pointing forward:
    // +Z = up, +Y = forward, -X = left.
    calibrateWith(imu, {0.0, 0.0, kG});

    // Left turn: +20 deg/s around +Z, +0.4 g along -X
    QVERIFY(imu.processGyroscope({0.0, 0.0, 20.0}));
    QVERIFY(imu.processAccelerometer({-0.4 * kG, 0.0, kG}));
    QVERIFY(qAbs(imu.yawRateDegPerSec() - 20.0) < 1e-6);
    QVERIFY(qAbs(imu.latG() - 0.4) < 1e-6);
  }

  void facingForwardCameraMountProducesCorrectSigns() {
    ImuProcessor imu;
    imu.setMountOrientation(ImuProcessor::FacingForward);

    // Screen facing forward (+Z forward, +Y up, +X left):
    calibrateWith(imu, {0.0, kG, 0.0});

    // Left turn: +18 deg/s around +Y, +0.5 g along +X
    QVERIFY(imu.processGyroscope({0.0, 18.0, 0.0}));
    QVERIFY(imu.processAccelerometer({+0.5 * kG, kG, 0.0}));
    QVERIFY(qAbs(imu.yawRateDegPerSec() - 18.0) < 1e-6);
    QVERIFY(qAbs(imu.latG() - 0.5) < 1e-6);
  }

  void imuYawFeedsSlipAngleSeamlessly() {
    ImuProcessor imu;
    calibrateWith(imu, {0.0, kG, 0.0});

    // Left turn at 72 km/h (20 m/s), steering 137 deg on 13.7:1 rack -> 10 deg
    // front wheel. Ideal yaw = 10 * 20 / 2.731 = 73.23 deg/s.
    // Actual IMU yaw = 58.59 deg/s -> 2.0 deg understeer.
    QVERIFY(imu.processGyroscope({0.0, 58.5866, 0.0}));
    const double slip =
        SlipAngle::calculate(137.0, imu.yawRateDegPerSec(), 72.0, 13.7);
    QVERIFY(qAbs(slip - 2.0) < 0.05);
  }
};

QTEST_MAIN(TestImuProcessor)
#include "test_imuprocessor.moc"
