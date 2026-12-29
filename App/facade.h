#ifndef FACADE_H
#define FACADE_H

#include <QObject>
#include <QTimer>

#include "datalogger.h"
#include "ds2message.h"
#include "location.h"
#include "requester.h"
#include "stncanprotocol.h"

class Facade : public QObject {
  Q_OBJECT

  Q_PROPERTY(Model *model READ model CONSTANT)
  Q_PROPERTY(DataLogger *logger READ logger CONSTANT)
  Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY modeChanged)
  Q_PROPERTY(bool canMode READ canMode NOTIFY modeChanged)
  Q_PROPERTY(bool hasDscBrakeYawLatg READ hasDscBrakeYawLatg NOTIFY
                 hasDscBrakeYawLatgChanged)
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

  explicit Facade(QObject *parent = nullptr);

  Model *model();
  DataLogger *logger();
  int mode() const;
  bool canMode() const;
  bool hasDscBrakeYawLatg() const;
  int delay() const;
  int responseTimeoutMs() const;
  int latency() const;

  int throttleAndRPMFrequency() const;
  int speedFrequency() const;
  int dscOffsetsFrequency() const;
  int dscSteeringAngleFrequency() const;
  int dscBrakeYawLatgFrequency() const;
  bool hasLocation() const;

signals:
  void sendData(const QByteArray &data);
  void modeChanged(int mode);
  void hasDscBrakeYawLatgChanged(bool available);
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
  void setMode(int mode);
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

private:
  std::shared_ptr<Model> m_model;
  Mode m_mode{KlineDs2};
  size_t index{};
  QByteArray buffer;
  DS2Parser parser;
  StnCanProtocol m_stnCan;
  QTimer m_canLogTimer;
  bool m_canDirty{false};
  qint64 m_lastCanFrameMs{0};
  DataLogger m_logger;
  int m_delay{};
  int m_responseTimeoutMs{500};
  int m_latency{};
  qint64 last_response{};

  int m_throttleAndRPMFrequency{1};
  int m_speedFrequency{0};
  int m_dscOffsetsFrequency{20};
  int m_dscSteeringAngleFrequency{1};
  int m_dscBrakeYawLatgFrequency{1};

  std::vector<Requester> requesters;
  Location location;
  bool m_connected{false};
  bool m_hasLocation{false};
  QTimer responseTimer;
};

#endif // FACADE_H
