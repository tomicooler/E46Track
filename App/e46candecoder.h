#ifndef E46CANDECODER_H
#define E46CANDECODER_H

#include <algorithm>
#include <optional>

#include "canframe.h"
#include "model.h"

// Decodes BMW E46 M3 (MSS54 DME + MK60 DSC / LWS) 500 kbps PT-CAN broadcast
// frames (11-bit identifiers, Intel / little-endian payloads) into Model.
//
// Supported PT-CAN IDs:
//   - 0x316 (DME1, ~100 Hz): Engine RPM in bytes 2..3 (LE) / 6.4
//   - 0x329 (DME2, ~100 Hz): Throttle position in byte 5 (0x00..0xFE -> 0..100%)
//                            mapped to E46Track's 0.75..3.94 V throttle scale,
//                            and binary brake pedal switch in byte 6 bit 0
//                            (0x01 = pressed -> 100.0, 0x00 = released -> 0.0)
//   - 0x1F0 (MK60, 50-100 Hz): 4 x 12-bit LE wheel speeds (/ 16.0 km/h);
//                              averages front-left & front-right so RWD rear
//                              wheelspin does not skew vehicle speed
//   - 0x1F3 (MK60 ASC3, ~100-145 Hz, optional):
//                              Two 10-bit unsigned offset-binary (zero = 512)
//                              inertial channels packed in the upper 10 bits
//                              (>> 6) of LE words B0..B1 (lateral G) and B4..B5
//                              (yaw rate). B2..B3 = 00 FF (unused AX on RWD
//                              E46 M3), B4 bit 0 = status flag.
//   - 0x1F5 (LWS, 50-100 Hz): Steering angle in bytes 0..1 (15-bit magnitude +
//                             bit 15 sign, 0.045 deg/LSB; left +, right -)
class E46CanDecoder {
public:
  static constexpr quint32 kIdDme1Rpm = 0x316;
  static constexpr quint32 kIdDme2Throttle = 0x329;
  static constexpr quint32 kIdAscWheelSpeeds = 0x1F0;
  static constexpr quint32 kIdAsc3Inertial = 0x1F3;
  static constexpr quint32 kIdLwsSteeringAngle = 0x1F5;

  // Match Dashboard.qml's throttleConverter (0.75 V = 0%, 3.94 V = 100%)
  static constexpr double kThrottleMinVolts = 0.75;
  static constexpr double kThrottleMaxVolts = 3.94;
  static constexpr double kSteeringAngleScale = 0.045;
  // MK60 0x1F0 reports 0x009 (0.5625 km/h) per wheel at complete standstill;
  // clamp raw values <= 9 to 0.0 so the speedometer reads 0 km/h when parked.
  static constexpr quint16 kWheelSpeedStandstillRaw = 9;
  // Binary brake switch mapped onto E46Track's 0..100 bar brake scale so the
  // Dashboard brake arc, TelemetryChart lane, and Replay work seamlessly.
  static constexpr double kBrakeSwitchPressedBar = 100.0;
  // MK60 0x1F3 10-bit zero-centered inertial scaling (provisional until
  // verified against driving test with 0x1F0 + 0x1F5 via a_y = v * omega).
  static constexpr int kMk60InertialZeroOffset = 512;
  static constexpr double kMk60LatgScaleGPerLsb = 0.005;
  static constexpr double kMk60YawScaleDegPerSecPerLsb = 0.25;

  static std::optional<double> decodeRpm(const QByteArray &data) {
    if (data.size() < 4) {
      return std::nullopt;
    }
    const quint16 raw =
        static_cast<quint16>(static_cast<quint8>(data.at(2))) |
        (static_cast<quint16>(static_cast<quint8>(data.at(3))) << 8);
    return static_cast<double>(raw) / 6.4;
  }

  static std::optional<double> decodeThrottleVoltage(const QByteArray &data) {
    if (data.size() < 6) {
      return std::nullopt;
    }
    const quint8 raw = static_cast<quint8>(data.at(5));
    const double fraction = std::clamp(static_cast<double>(raw) / 254.0, 0.0, 1.0);
    return kThrottleMinVolts + fraction * (kThrottleMaxVolts - kThrottleMinVolts);
  }

  static std::optional<double> decodeBrakeSwitch(const QByteArray &data) {
    if (data.size() < 7) {
      return std::nullopt;
    }
    const bool pressed = (static_cast<quint8>(data.at(6)) & 0x01u) != 0;
    return pressed ? kBrakeSwitchPressedBar : 0.0;
  }

  static std::optional<double> decodeFrontWheelSpeedKmh(const QByteArray &data) {
    if (data.size() < 4) {
      return std::nullopt;
    }
    // Each wheel speed is an unsigned 12-bit little-endian integer (0.0625 km/h):
    //   FL: byte 0 + lower 4 bits of byte 1
    //   FR: byte 2 + lower 4 bits of byte 3
    // Average the two non-driven front wheels to avoid RWD rear wheelspin error.
    const quint16 flRaw =
        static_cast<quint16>(static_cast<quint8>(data.at(0))) |
        ((static_cast<quint16>(static_cast<quint8>(data.at(1))) & 0x0Fu) << 8);
    const quint16 frRaw =
        static_cast<quint16>(static_cast<quint8>(data.at(2))) |
        ((static_cast<quint16>(static_cast<quint8>(data.at(3))) & 0x0Fu) << 8);
    const double flKmh = flRaw <= kWheelSpeedStandstillRaw
                             ? 0.0
                             : static_cast<double>(flRaw) / 16.0;
    const double frKmh = frRaw <= kWheelSpeedStandstillRaw
                             ? 0.0
                             : static_cast<double>(frRaw) / 16.0;
    return (flKmh + frKmh) * 0.5;
  }

  static std::optional<double> decodeSteeringAngleDeg(const QByteArray &data) {
    if (data.size() < 2) {
      return std::nullopt;
    }
    // Sign-magnitude 16-bit LE (identical to MK60 DS2 DID 0x01F5):
    // bits 0..14 = magnitude, bit 15 = sign (0 = left/+, 1 = right/-).
    const int raw =
        static_cast<int>(static_cast<quint8>(data.at(0))) |
        (static_cast<int>(static_cast<quint8>(data.at(1))) << 8);
    const int magnitude = raw & 0x7FFF;
    const int sign = (raw & 0x8000) != 0 ? -1 : 1;
    return static_cast<double>(magnitude * sign) * kSteeringAngleScale;
  }

  static std::optional<double> decodeMk60Latg(const QByteArray &data) {
    if (data.size() < 2) {
      return std::nullopt;
    }
    const quint16 raw16 =
        static_cast<quint16>(static_cast<quint8>(data.at(0))) |
        (static_cast<quint16>(static_cast<quint8>(data.at(1))) << 8);
    const int centered = static_cast<int>(raw16 >> 6) - kMk60InertialZeroOffset;
    return static_cast<double>(centered) * kMk60LatgScaleGPerLsb;
  }

  static std::optional<double> decodeMk60YawDegPerSec(const QByteArray &data) {
    if (data.size() < 6) {
      return std::nullopt;
    }
    const quint16 raw16 =
        static_cast<quint16>(static_cast<quint8>(data.at(4))) |
        (static_cast<quint16>(static_cast<quint8>(data.at(5))) << 8);
    const int centered = static_cast<int>(raw16 >> 6) - kMk60InertialZeroOffset;
    return static_cast<double>(centered) * kMk60YawScaleDegPerSecPerLsb;
  }

  static bool decode(const CanFrame &frame, Model &model,
                     bool decodeMk60Inertial = true) {
    switch (frame.id) {
    case kIdDme1Rpm:
      if (const auto rpm = decodeRpm(frame.data)) {
        model.setRpm(*rpm);
        return true;
      }
      return false;

    case kIdDme2Throttle: {
      bool decoded = false;
      if (const auto volts = decodeThrottleVoltage(frame.data)) {
        model.setThrottle(*volts);
        decoded = true;
      }
      if (const auto brake = decodeBrakeSwitch(frame.data)) {
        model.setBrake(*brake);
        decoded = true;
      }
      return decoded;
    }

    case kIdAscWheelSpeeds:
      if (const auto kmh = decodeFrontWheelSpeedKmh(frame.data)) {
        model.setSpeed(*kmh);
        return true;
      }
      return false;

    case kIdAsc3Inertial: {
      if (!decodeMk60Inertial) {
        return false;
      }
      bool decoded = false;
      if (const auto latg = decodeMk60Latg(frame.data)) {
        model.setLatg(*latg);
        decoded = true;
      }
      if (const auto yaw = decodeMk60YawDegPerSec(frame.data)) {
        model.setYaw(*yaw);
        decoded = true;
      }
      return decoded;
    }

    case kIdLwsSteeringAngle:
      if (const auto angle = decodeSteeringAngleDeg(frame.data)) {
        model.setSteeringAngle(*angle);
        return true;
      }
      return false;

    default:
      return false;
    }
  }
};

#endif // E46CANDECODER_H
