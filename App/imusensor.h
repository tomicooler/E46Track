#ifndef IMUSENSOR_H
#define IMUSENSOR_H

#include <QObject>

#include <memory>

#include "imuprocessor.h"
#include "model.h"

#ifdef E46TRACK_HAS_SENSORS
#include <QAccelerometer>
#include <QGyroscope>
#endif

// Hardware bridge from Qt6::Sensors (QGyroscope + QAccelerometer at 50 Hz) to
// ImuProcessor and Model. Compiles cleanly as a no-op stub on desktop builds
// where Qt6::Sensors is not installed; always enabled on Android.
class ImuSensor : public QObject {
  Q_OBJECT

public:
  explicit ImuSensor(const std::shared_ptr<Model> &model,
                     QObject *parent = nullptr);
  ~ImuSensor() override;

  bool available() const;
  bool active() const;
  bool calibrated() const;
  bool calibrating() const;
  int mountOrientation() const;

  void setMountOrientation(int orientation);
  void start();
  void stop();
  void calibrate();

signals:
  void activeChanged(bool active);
  void calibratedChanged(bool calibrated);
  void calibratingChanged(bool calibrating);
  void mountOrientationChanged(int orientation);

private slots:
#ifdef E46TRACK_HAS_SENSORS
  void handleGyroReading();
  void handleAccelReading();
#endif

private:
  void syncCalibrationSignals(bool prevCalibrated, bool prevCalibrating);

  std::shared_ptr<Model> m_model;
  ImuProcessor m_processor;
  bool m_available{false};
  bool m_active{false};
  bool m_pausedByBackground{false};

#ifdef E46TRACK_HAS_SENSORS
  QGyroscope m_gyro;
  QAccelerometer m_accel;
#endif
};

#endif // IMUSENSOR_H
