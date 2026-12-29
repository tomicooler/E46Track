#ifndef IMUPROCESSOR_H
#define IMUPROCESSOR_H

#include <cmath>

// Pure 3D IMU calibration, mount-orientation projection, and low-pass filtering
// for converting a smartphone's 3-axis gyroscope (deg/s) and 3-axis
// accelerometer (m/s^2) into E46Track's vehicle-frame yaw rate and lateral G.
//
// Coordinate & sign conventions (matching MK60 DSC K-Line telemetry):
//   - Left turn  -> yawRate > 0 [deg/s], latG > 0 [g]
//   - Right turn -> yawRate < 0 [deg/s], latG < 0 [g]
//
// Physics of mount-angle invariance:
//   1. While stationary on level ground, the accelerometer measures the upward
//      normal reaction force (+9.80665 m/s^2 along the car's vertical up axis
//      u_up). Averaging samples while parked yields both the gravity vector
//      g_cal (hence u_up = normalize(g_cal)) and the static MEMS gyroscope
//      zero-rate bias b_gyro.
//   2. True vehicle yaw rate is the dot product of the bias-corrected gyro
//      vector with u_up:
//          yawRate = (gyro - b_gyro) . u_up
//      Because rotation around gravity is invariant to horizontal phone
//      rotation and tilt, yaw rate is accurate for ANY rigid 3D mount angle
//      (portrait, landscape left/right, tilted back/sideways).
//   3. Lateral acceleration removes gravity (a_lin = accel - g_cal) and
//      projects onto the car's horizontal left axis u_left, derived by
//      orthogonalizing the mount's known forward/rear axis against u_up:
//        - FacingDriver (screen faces driver, +Z rearward):
//            u_left = normalize(rear_horiz x u_up)
//            Works automatically in portrait, landscape-left, landscape-right,
//            and arbitrary pitch/roll tilt.
//        - FlatScreenUp (screen up, +Y forward):
//            u_left = normalize(u_up x fwd_horiz)
//        - FacingForward (screen away from driver, +Z forward):
//            u_left = normalize(u_up x fwd_horiz)
class ImuProcessor {
public:
  struct Vec3 {
    double x{0.0};
    double y{0.0};
    double z{0.0};
  };

  enum MountOrientation : int {
    FacingDriver = 0,
    FlatScreenUp = 1,
    FacingForward = 2,
  };

  static constexpr double kStandardGravity = 9.80665;
  static constexpr int kCalibrationSamples = 25; // ~0.5 s at 50 Hz
  static constexpr double kYawFilterAlpha = 0.45;
  static constexpr double kLatgFilterAlpha = 0.35;

  ImuProcessor() { rebuildAxesFromDefault(); }

  MountOrientation mountOrientation() const { return m_orientation; }

  void setMountOrientation(MountOrientation orientation) {
    if (m_orientation == orientation) {
      return;
    }
    m_orientation = orientation;
    if (m_calibrated) {
      rebuildLeftAxis();
    } else {
      rebuildAxesFromDefault();
    }
  }

  static MountOrientation orientationFromInt(int value) {
    if (value == static_cast<int>(FlatScreenUp)) {
      return FlatScreenUp;
    }
    if (value == static_cast<int>(FacingForward)) {
      return FacingForward;
    }
    return FacingDriver;
  }

  void startCalibration() {
    m_calibrating = true;
    m_calibrated = false;
    m_accelCalSum = {};
    m_accelCalCount = 0;
    m_gyroCalSum = {};
    m_gyroCalCount = 0;
    m_yawFiltered = 0.0;
    m_latgFiltered = 0.0;
    m_hasYawSample = false;
    m_hasLatgSample = false;
  }

  bool isCalibrating() const { return m_calibrating; }
  bool isCalibrated() const { return m_calibrated; }

  double yawRateDegPerSec() const { return m_yawFiltered; }
  double latG() const { return m_latgFiltered; }

  Vec3 upAxis() const { return m_upAxis; }
  Vec3 leftAxis() const { return m_leftAxis; }
  Vec3 gyroBias() const { return m_gyroBias; }

  // Feeds a raw 3-axis gyroscope reading [deg/s]. Returns true when a live
  // yaw output value is produced (false while collecting calibration samples).
  bool processGyroscope(const Vec3 &gyroDegPerSec) {
    if (m_calibrating) {
      m_gyroCalSum = add(m_gyroCalSum, gyroDegPerSec);
      ++m_gyroCalCount;
      tryFinishCalibration();
      return false;
    }

    const Vec3 corrected = sub(gyroDegPerSec, m_gyroBias);
    const double rawYaw = dot(corrected, m_upAxis);
    if (!m_hasYawSample) {
      m_yawFiltered = rawYaw;
      m_hasYawSample = true;
    } else {
      m_yawFiltered =
          kYawFilterAlpha * rawYaw + (1.0 - kYawFilterAlpha) * m_yawFiltered;
    }
    return true;
  }

  // Feeds a raw 3-axis accelerometer reading [m/s^2]. Returns true when a live
  // lateral-G output value is produced (false while calibrating).
  bool processAccelerometer(const Vec3 &accelMps2) {
    if (m_calibrating) {
      m_accelCalSum = add(m_accelCalSum, accelMps2);
      ++m_accelCalCount;
      tryFinishCalibration();
      return false;
    }

    const Vec3 linearAccel = sub(accelMps2, m_gravityVec);
    const double rawLatG = dot(linearAccel, m_leftAxis) / kStandardGravity;
    if (!m_hasLatgSample) {
      m_latgFiltered = rawLatG;
      m_hasLatgSample = true;
    } else {
      m_latgFiltered =
          kLatgFilterAlpha * rawLatG + (1.0 - kLatgFilterAlpha) * m_latgFiltered;
    }
    return true;
  }

private:
  static Vec3 add(const Vec3 &a, const Vec3 &b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
  }

  static Vec3 sub(const Vec3 &a, const Vec3 &b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
  }

  static Vec3 scale(const Vec3 &v, double s) {
    return {v.x * s, v.y * s, v.z * s};
  }

  static double dot(const Vec3 &a, const Vec3 &b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
  }

  static Vec3 cross(const Vec3 &a, const Vec3 &b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x};
  }

  static double norm(const Vec3 &v) { return std::sqrt(dot(v, v)); }

  static Vec3 normalize(const Vec3 &v, const Vec3 &fallback) {
    const double n = norm(v);
    if (n < 1e-6) {
      return fallback;
    }
    return scale(v, 1.0 / n);
  }

  void tryFinishCalibration() {
    if (m_accelCalCount < kCalibrationSamples ||
        m_gyroCalCount < kCalibrationSamples) {
      return;
    }

    const Vec3 meanAccel =
        scale(m_accelCalSum, 1.0 / static_cast<double>(m_accelCalCount));
    if (norm(meanAccel) < 1.0) {
      // Degenerate zero accel vector; fall back to mount default gravity.
      rebuildAxesFromDefault();
    } else {
      m_gravityVec = meanAccel;
      m_upAxis = normalize(m_gravityVec, {0.0, 1.0, 0.0});
      rebuildLeftAxis();
    }

    m_gyroBias =
        scale(m_gyroCalSum, 1.0 / static_cast<double>(m_gyroCalCount));
    m_calibrating = false;
    m_calibrated = true;
  }

  void rebuildAxesFromDefault() {
    switch (m_orientation) {
    case FlatScreenUp:
      m_gravityVec = {0.0, 0.0, kStandardGravity};
      m_upAxis = {0.0, 0.0, 1.0};
      break;
    case FacingForward:
    case FacingDriver:
    default:
      m_gravityVec = {0.0, kStandardGravity, 0.0};
      m_upAxis = {0.0, 1.0, 0.0};
      break;
    }
    rebuildLeftAxis();
  }

  void rebuildLeftAxis() {
    // Derive horizontal unit left vector orthogonal to calibrated u_up.
    // If the mount hint axis happens to be nearly collinear with u_up (e.g.,
    // phone laid flat while FacingDriver is selected), fall back cleanly to
    // the FlatScreenUp horizontal reference so there is never a singularity.
    auto projectOrthogonal = [this](const Vec3 &hint) {
      return sub(hint, scale(m_upAxis, dot(hint, m_upAxis)));
    };

    if (m_orientation == FacingDriver) {
      // Screen faces driver -> +Z points rearward. left = rear x up.
      const Vec3 rearProj = projectOrthogonal({0.0, 0.0, 1.0});
      if (norm(rearProj) >= 0.2) {
        const Vec3 rearAxis = normalize(rearProj, {0.0, 0.0, 1.0});
        m_leftAxis = normalize(cross(rearAxis, m_upAxis), {-1.0, 0.0, 0.0});
        return;
      }
    } else if (m_orientation == FacingForward) {
      // Screen faces forward -> +Z points forward. left = up x forward.
      const Vec3 fwdProj = projectOrthogonal({0.0, 0.0, 1.0});
      if (norm(fwdProj) >= 0.2) {
        const Vec3 fwdAxis = normalize(fwdProj, {0.0, 0.0, 1.0});
        m_leftAxis = normalize(cross(m_upAxis, fwdAxis), {1.0, 0.0, 0.0});
        return;
      }
    }

    // FlatScreenUp (or fallback when screen is flat): +Y points forward.
    // left = up x forward.
    const Vec3 fwdProj = projectOrthogonal({0.0, 1.0, 0.0});
    const Vec3 fwdAxis = normalize(fwdProj, {0.0, 1.0, 0.0});
    m_leftAxis = normalize(cross(m_upAxis, fwdAxis), {-1.0, 0.0, 0.0});
  }

  MountOrientation m_orientation{FacingDriver};
  Vec3 m_gravityVec{0.0, kStandardGravity, 0.0};
  Vec3 m_upAxis{0.0, 1.0, 0.0};
  Vec3 m_leftAxis{-1.0, 0.0, 0.0};
  Vec3 m_gyroBias{};

  bool m_calibrating{false};
  bool m_calibrated{false};
  Vec3 m_accelCalSum{};
  int m_accelCalCount{0};
  Vec3 m_gyroCalSum{};
  int m_gyroCalCount{0};

  double m_yawFiltered{0.0};
  double m_latgFiltered{0.0};
  bool m_hasYawSample{false};
  bool m_hasLatgSample{false};
};

#endif // IMUPROCESSOR_H
