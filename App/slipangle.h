#ifndef SLIPANGLE_H
#define SLIPANGLE_H

#include <cmath>

// Understeer / Oversteer Slip Angle Calculation (Steady-State Bicycle Model)
// =========================================================================
//
// Why understeer/oversteer slip angle (alpha_f - alpha_r) instead of vehicle
// body sideslip angle (beta)?
// -------------------------------------------------------------------------
// In vehicle dynamics there are two distinct "slip angle" quantities:
//
//   1. Vehicle body sideslip angle (beta = atan2(v_y, v_x)):
//      Its exact kinematic derivative is:
//          d(beta)/dt = a_y / v - r
//      where a_y is lateral acceleration [m/s^2], v is vehicle speed [m/s],
//      and r is yaw rate [rad/s].
//      Recovering beta requires numerical integration over time. On an E46
//      communicating over 9600-baud K-Line (~5 Hz) with 1 Hz phone GPS speed,
//      even a tiny 0.02 g accelerometer bias, road banking, or GPS speed lag
//      causes the integral to drift several degrees per second, making raw
//      integrated beta unusable without a high-rate IMU + RTK-GPS Kalman
//      filter.
//
//   2. Understeer / oversteer slip angle (Delta_alpha = alpha_f - alpha_r):
//      In the single-track (bicycle) model with front/rear axle distances a, b
//      (wheelbase L = a + b):
//          alpha_f = delta_f - (a * r) / v - beta
//          alpha_r =           (b * r) / v - beta
//      Subtracting the two equations eliminates the unknown body sideslip beta
//      completely, yielding an exact, drift-free algebraic expression:
//          Delta_alpha = alpha_f - alpha_r = delta_f - (L * r) / v
//
//      where:
//        - delta_f = steeringAngle / steeringRatio   [deg]
//            Actual front road-wheel steer angle derived from the MK60/LWS
//            steering wheel sensor and the car's steering rack ratio.
//        - delta_ack = (L * r) / v                   [deg]
//            Ackermann (zero-slip / neutral-steer) front wheel angle required
//            to produce yaw rate r [deg/s] at speed v [m/s]. Note that the
//            deg->rad and rad->deg conversion factors cancel out cleanly:
//              (L * (r_deg * pi/180) / v) * (180/pi) = (L * r_deg) / v.
//
// Turn-direction sign normalization:
// -------------------------------------------------------------------------
// Both steeringAngle and yawRate in E46Track use positive = left turn,
// negative = right turn. Without normalizing by turn direction, understeer
// would be positive in left turns and negative in right turns. Multiplying by
// turnSign (+1 for left turns, -1 for right turns) gives a consistent,
// intuitive driver-facing sign in both directions:
//
//   Delta_alpha > 0  ->  Understeer (front tires slipping more than rear)
//   Delta_alpha ~ 0  ->  Neutral / optimal balance
//   Delta_alpha < 0  ->  Oversteer  (rear tires slipping more than front,
//                        including countersteering where steering and yaw have
//                        opposite signs)
//
// Low-speed gating:
// -------------------------------------------------------------------------
// Because 1/v diverges as speed -> 0, the result is gated to 0.0 below
// kMinSpeedKmh (15 km/h) so pit-lane and parking maneuvers do not produce
// artificial spikes.
//
// Common BMW E46 steering rack ratios (steering wheel : front road wheel):
//   - E46 M3 Standard:                  15.4 : 1 (~3.2 turns lock-to-lock)
//   - E46 M3 ZCP / CSL:                 14.5 : 1 (~3.0 turns lock-to-lock)
//   - E46 330i Yellow (712) / Purple (067) Tag:
//                                       13.7 : 1 (~3.0 turns, 50 mm/turn;
//                                                 same ratio, Yellow Tag has
//                                                 heavier hydraulic valving)
//   - BMW Z3 2.7-turn linear:           13.1 : 1 (~2.7 turns)
//   - Aftermarket Black Label 2.5-turn: 11.5 : 1 (~2.5 turns, ~60 mm/turn)
namespace SlipAngle {

inline constexpr double kE46WheelbaseMeters = 2.731;
inline constexpr double kDefaultSteeringRatio = 15.4;
inline constexpr double kMinSteeringRatio = 5.0;
inline constexpr double kMaxSteeringRatio = 30.0;
inline constexpr double kMinSpeedKmh = 15.0;

inline double calculate(double steeringAngleDeg, double yawRateDegPerSec,
                        double speedKmh,
                        double steeringRatio = kDefaultSteeringRatio,
                        double wheelbaseMeters = kE46WheelbaseMeters) {
  if (speedKmh < kMinSpeedKmh || steeringRatio <= 0.0 ||
      wheelbaseMeters <= 0.0) {
    return 0.0;
  }

  const double speedMps = speedKmh / 3.6;
  const double frontWheelDeg = steeringAngleDeg / steeringRatio;
  const double ackermannDeg = (wheelbaseMeters * yawRateDegPerSec) / speedMps;

  double turnSign = 1.0;
  if (std::abs(yawRateDegPerSec) > 1e-6) {
    turnSign = yawRateDegPerSec > 0.0 ? 1.0 : -1.0;
  } else if (std::abs(steeringAngleDeg) > 1e-6) {
    turnSign = steeringAngleDeg > 0.0 ? 1.0 : -1.0;
  } else {
    return 0.0;
  }

  return turnSign * (frontWheelDeg - ackermannDeg);
}

} // namespace SlipAngle

#endif // SLIPANGLE_H
