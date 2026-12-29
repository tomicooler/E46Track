#include "imusensor.h"

#include <QDebug>
#include <QGuiApplication>

namespace {

constexpr int kImuTargetRateHz = 50;

} // namespace

ImuSensor::ImuSensor(const std::shared_ptr<Model> &model, QObject *parent)
    : QObject(parent), m_model(model) {
#ifdef E46TRACK_HAS_SENSORS
  const bool hasGyro = !QSensor::sensorsForType(QGyroscope::sensorType).isEmpty();
  const bool hasAccel =
      !QSensor::sensorsForType(QAccelerometer::sensorType).isEmpty();
  m_available = hasGyro && hasAccel;

  if (m_available) {
    m_gyro.setDataRate(kImuTargetRateHz);
    m_accel.setDataRate(kImuTargetRateHz);
    connect(&m_gyro, &QGyroscope::readingChanged, this,
            &ImuSensor::handleGyroReading);
    connect(&m_accel, &QAccelerometer::readingChanged, this,
            &ImuSensor::handleAccelReading);

    if (const auto *const gui =
            qobject_cast<const QGuiApplication *const>(qApp)) {
      connect(gui, &QGuiApplication::applicationStateChanged, this,
              [this](Qt::ApplicationState state) {
                if (!m_active)
                  return;
                if (state == Qt::ApplicationState::ApplicationActive) {
                  if (m_pausedByBackground) {
                    m_pausedByBackground = false;
                    m_gyro.start();
                    m_accel.start();
                  }
                } else {
                  m_pausedByBackground = true;
                  m_gyro.stop();
                  m_accel.stop();
                }
              });
    }
  } else {
    qDebug() << "IMU sensors unavailable (gyro:" << hasGyro
             << "accel:" << hasAccel << ")";
  }
#endif
}

ImuSensor::~ImuSensor() { stop(); }

bool ImuSensor::available() const { return m_available; }

bool ImuSensor::active() const { return m_active; }

bool ImuSensor::calibrated() const { return m_processor.isCalibrated(); }

bool ImuSensor::calibrating() const { return m_processor.isCalibrating(); }

int ImuSensor::mountOrientation() const {
  return static_cast<int>(m_processor.mountOrientation());
}

void ImuSensor::setMountOrientation(int orientation) {
  const auto next = ImuProcessor::orientationFromInt(orientation);
  if (m_processor.mountOrientation() == next)
    return;

  m_processor.setMountOrientation(next);
  emit mountOrientationChanged(static_cast<int>(next));
}

void ImuSensor::start() {
  if (!m_available || m_active)
    return;

  const bool prevCal = m_processor.isCalibrated();
  const bool prevCalib = m_processor.isCalibrating();
  if (!m_processor.isCalibrated()) {
    m_processor.startCalibration();
  }
  syncCalibrationSignals(prevCal, prevCalib);

#ifdef E46TRACK_HAS_SENSORS
  m_pausedByBackground = false;
  m_gyro.start();
  m_accel.start();
#endif

  m_active = true;
  emit activeChanged(true);
}

void ImuSensor::stop() {
  if (!m_active)
    return;

#ifdef E46TRACK_HAS_SENSORS
  m_gyro.stop();
  m_accel.stop();
  m_pausedByBackground = false;
#endif

  m_active = false;
  emit activeChanged(false);
}

void ImuSensor::calibrate() {
  if (!m_available)
    return;

  const bool prevCal = m_processor.isCalibrated();
  const bool prevCalib = m_processor.isCalibrating();
  m_processor.startCalibration();
  syncCalibrationSignals(prevCal, prevCalib);

  // If not currently streaming (e.g. user tapped Calibrate in Configuration
  // while parked before connecting), start briefly until calibration finishes.
#ifdef E46TRACK_HAS_SENSORS
  if (!m_active) {
    m_gyro.start();
    m_accel.start();
  }
#endif
}

#ifdef E46TRACK_HAS_SENSORS
void ImuSensor::handleGyroReading() {
  const auto *const reading = m_gyro.reading();
  if (!reading)
    return;

  const bool prevCal = m_processor.isCalibrated();
  const bool prevCalib = m_processor.isCalibrating();
  const bool produced =
      m_processor.processGyroscope({reading->x(), reading->y(), reading->z()});
  syncCalibrationSignals(prevCal, prevCalib);

  if (!m_active && m_processor.isCalibrated()) {
    m_gyro.stop();
    m_accel.stop();
    return;
  }

  if (m_active && produced && m_model) {
    m_model->setYaw(m_processor.yawRateDegPerSec());
  }
}

void ImuSensor::handleAccelReading() {
  const auto *const reading = m_accel.reading();
  if (!reading)
    return;

  const bool prevCal = m_processor.isCalibrated();
  const bool prevCalib = m_processor.isCalibrating();
  const bool produced = m_processor.processAccelerometer(
      {reading->x(), reading->y(), reading->z()});
  syncCalibrationSignals(prevCal, prevCalib);

  if (!m_active && m_processor.isCalibrated()) {
    m_gyro.stop();
    m_accel.stop();
    return;
  }

  if (m_active && produced && m_model) {
    m_model->setLatg(m_processor.latG());
  }
}
#endif

void ImuSensor::syncCalibrationSignals(bool prevCalibrated,
                                       bool prevCalibrating) {
  if (prevCalibrated != m_processor.isCalibrated()) {
    emit calibratedChanged(m_processor.isCalibrated());
  }
  if (prevCalibrating != m_processor.isCalibrating()) {
    emit calibratingChanged(m_processor.isCalibrating());
  }
}
