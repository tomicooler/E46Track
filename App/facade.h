#ifndef FACADE_H
#define FACADE_H

#include <QObject>
#include <QTimer>

#include "datalogger.h"
#include "ds2message.h"
#include "imusensor.h"
#include "location.h"
#include "requester.h"
#include "stncanprotocol.h"
#include "telemetryhistory.h"

class Facade : public QObject {
  Q_OBJECT

  Q_PROPERTY(Model *model READ model CONSTANT)
  Q_PROPERTY(DataLogger *logger READ logger CONSTANT)
  Q_PROPERTY(TelemetryHistory *history READ history CONSTANT)
  Q_PROPERTY(int chartWindowSeconds READ chartWindowSeconds WRITE
                 setChartWindowSeconds NOTIFY chartWindowSecondsChanged)
  Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY modeChanged)
  Q_PROPERTY(bool canMode READ canMode NOTIFY modeChanged)
  Q_PROPERTY(bool hasDscBrakeYawLatg READ hasDscBrakeYawLatg NOTIFY
                 hasDscBrakeYawLatgChanged)
  Q_PROPERTY(bool hasBrake READ hasBrake NOTIFY telemetryAvailabilityChanged)
  Q_PROPERTY(bool hasYaw READ hasYaw NOTIFY telemetryAvailabilityChanged)
  Q_PROPERTY(bool hasLatg READ hasLatg NOTIFY telemetryAvailabilityChanged)
  Q_PROPERTY(bool imuAvailable READ imuAvailable CONSTANT)
  Q_PROPERTY(int ptCanInertialSource READ ptCanInertialSource WRITE
                 setPtCanInertialSource NOTIFY ptCanInertialSourceChanged)
  Q_PROPERTY(int imuMountOrientation READ imuMountOrientation WRITE
                 setImuMountOrientation NOTIFY imuMountOrientationChanged)
  Q_PROPERTY(bool imuCalibrated READ imuCalibrated NOTIFY imuCalibratedChanged)
  Q_PROPERTY(
      bool imuCalibrating READ imuCalibrating NOTIFY imuCalibratingChanged)
  Q_PROPERTY(int delay READ delay WRITE setDelay NOTIFY delayChanged)
  Q_PROPERTY(int responseTimeoutMs READ responseTimeoutMs WRITE
                 setResponseTimeoutMs NOTIFY responseTimeoutMsChanged)
  Q_PROPERTY(int latency READ latency WRITE setLatency NOTIFY latencyChanged)
  Q_PROPERTY(bool hasLocation READ hasLocation CONSTANT)

  Q_PROPERTY(
      int throttleAndRPMFrequency READ throttleAndRPMFrequency WRITE
          setThrottleAndRPMFrequency NOTIFY throttleAndRPMFrequencyChanged)
  Q_PROPERTY(int speedFrequency READ speedFrequency WRITE setSpeedFrequency
                 NOTIFY speedFrequencyChanged)
  Q_PROPERTY(int dscOffsetsFrequency READ dscOffsetsFrequency WRITE
                 setDscOffsetsFrequency NOTIFY dscOffsetsFrequencyChanged)
  Q_PROPERTY(
      int dscSteeringAngleFrequency READ dscSteeringAngleFrequency WRITE
          setDscSteeringAngleFrequency NOTIFY dscSteeringAngleFrequencyChanged)
  Q_PROPERTY(
      int dscBrakeYawLatgFrequency READ dscBrakeYawLatgFrequency WRITE
          setDscBrakeYawLatgFrequency NOTIFY dscBrakeYawLatgFrequencyChanged)

public:
  enum Mode {
    KlineDs2 = 0,
    PtCanStn = 1,
  };
  Q_ENUM(Mode)

  enum PtCanInertialSource {
    InertialOff = 0,
    InertialPhoneImu = 1,
    InertialMk60Can = 2,
  };
  Q_ENUM(PtCanInertialSource)

  explicit Facade(QObject *parent = nullptr);

  Model *model();
  DataLogger *logger();
  TelemetryHistory *history();
  int chartWindowSeconds() const;
  int mode() const;
  bool canMode() const;
  bool hasDscBrakeYawLatg() const;
  bool hasBrake() const;
  bool hasYaw() const;
  bool hasLatg() const;
  bool imuAvailable() const;
  int ptCanInertialSource() const;
  int imuMountOrientation() const;
  bool imuCalibrated() const;
  bool imuCalibrating() const;
  int delay() const;

  Q_INVOKABLE void calibrateImu();
  int responseTimeoutMs() const;
  int latency() const;

  int throttleAndRPMFrequency() const;
  int speedFrequency() const;
  int dscOffsetsFrequency() const;
  int dscSteeringAngleFrequency() const;
  int dscBrakeYawLatgFrequency() const;
  bool hasLocation() const;
  bool useGpsSpeed() const;

signals:
  void sendData(const QByteArray &data);
  void chartWindowSecondsChanged(int seconds);
  void modeChanged(int mode);
  void hasDscBrakeYawLatgChanged(bool available);
  void telemetryAvailabilityChanged();
  void ptCanInertialSourceChanged(int source);
  void imuMountOrientationChanged(int orientation);
  void imuCalibratedChanged(bool calibrated);
  void imuCalibratingChanged(bool calibrating);
  void canError(const QString &message);
  void delayChanged(int delay);
  void responseTimeoutMsChanged(int responseTimeoutMs);
  void latencyChanged(int latency);

  void throttleAndRPMFrequencyChanged(int throttleAndRPMFrequency);
  void speedFrequencyChanged(int speedFrequency);
  void dscOffsetsFrequencyChanged(int dscOffsetsFrequency);
  void dscSteeringAngleFrequencyChanged(int dscSteeringAngleFrequency);
  void dscBrakeYawLatgFrequencyChanged(int dscBrakeYawLatgFrequency);

public slots:
  void sendRequest();
  void dataReceived(const QByteArray &data);
  void connected();
  void disconnected();
  void setChartWindowSeconds(int seconds);
  void setMode(int mode);
  void setPtCanInertialSource(int source);
  void setImuMountOrientation(int orientation);
  void setDelay(int delay);
  void setResponseTimeoutMs(int responseTimeoutMs);
  void setLatency(int latency);

  void setThrottleAndRPMFrequency(int throttleAndRPMFrequency);
  void setSpeedFrequency(int speedFrequency);
  void setDscOffsetsFrequency(int dscOffsetsFrequency);
  void setDscSteeringAngleFrequency(int dscSteeringAngleFrequency);
  void setDscBrakeYawLatgFrequency(int dscBrakeYawLatgFrequency);

  void responseTimeout();

private slots:
  void handleCanFrame(const CanFrame &frame);
  void emitCanSnapshot();

private:
  bool hasEnabledRequester() const;
  void chooseNextRequester();
  void resumeIfIdle();
  void updateGpsSpeedSource();
  void updateImuRunningState();

private:
  std::shared_ptr<Model> m_model;
  Mode m_mode{KlineDs2};
  PtCanInertialSource m_ptCanInertialSource{InertialPhoneImu};
  size_t index{};
  QByteArray buffer;
  DS2Parser parser;
  StnCanProtocol m_stnCan;
  QTimer m_canLogTimer;
  bool m_canDirty{false};
  qint64 m_lastCanFrameMs{0};
  DataLogger m_logger;
  TelemetryHistory m_history;
  int m_delay{};
  int m_responseTimeoutMs{2000};
  int m_latency{};
  qint64 last_response{};

  int m_throttleAndRPMFrequency{1};
  int m_speedFrequency{0};
  int m_dscOffsetsFrequency{20};
  int m_dscSteeringAngleFrequency{1};
  int m_dscBrakeYawLatgFrequency{1};

  std::vector<Requester> requesters;
  Location location;
  ImuSensor m_imu;
  bool m_connected{false};
  bool m_awaitingResponse{false};
  bool m_hasLocation{false};
  QTimer m_requestTimer;
  QTimer responseTimer;
};

#endif // FACADE_H
