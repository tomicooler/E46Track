#include "facade.h"

#include <QDateTime>
#include <QDebug>
#include <QTimer>

#include <algorithm>

#include "e46candecoder.h"

namespace {

constexpr int kCanSnapshotIntervalMs = 20; // 50 Hz CSV pacing for PT-CAN mode

enum RequesterIndex : size_t {
  DmeThrottleAndRpm = 0,
  DmeSpeed = 1,
  DscOffsets = 2,
  DscSteeringAngle = 3,
  DscBrakeYawLatg = 4,
};

bool isExpectedResponse(const DS2Message &request, const DS2Message &message) {
  if (request.ecu == QByteArray::fromHex("12")) {
    return message.ecu == QByteArray::fromHex("12") &&
           message.data.startsWith(QByteArray::fromHex("a0"));
  }
  if (request.ecu == QByteArray::fromHex("b829f1")) {
    return message.ecu == QByteArray::fromHex("b8f129");
  }
  return false;
}

} // namespace

Facade::Facade(QObject *parent)
    : QObject(parent), m_model(std::make_shared<Model>()),
      // Keep DME (0x12) and DSC (0x29) requests grouped to minimize ECU
      // protocol switching on bridged Pins 7 & 8, and ensure DSC offsets
      // (21 02) runs before steering/brake queries on initial connect.
      requesters{
          Requester{DS2Message{QByteArray::fromHex("12"),
                               QByteArray::fromHex("0b03")},
                    {std::make_shared<Throttle>(), std::make_shared<RPM>()},
                    m_model,
                    m_throttleAndRPMFrequency,
                    quint8{36}},
          Requester{DS2Message{QByteArray::fromHex("12"),
                               QByteArray::fromHex("0b13")},
                    {std::make_shared<Speed>()},
                    m_model,
                    m_speedFrequency,
                    quint8{91}},
          Requester{DS2Message{QByteArray::fromHex("b829f1"),
                               QByteArray::fromHex("2102")},
                    {}, // DSC offsets, must be sent
                    m_model,
                    m_dscOffsetsFrequency,
                    quint8{12}},
          Requester{DS2Message{QByteArray::fromHex("b829f1"),
                               QByteArray::fromHex("2201f5")},
                    {std::make_shared<SteeringAngle>()},
                    m_model,
                    m_dscSteeringAngleFrequency,
                    quint8{12}},
          Requester{DS2Message{QByteArray::fromHex("b829f1"),
                               QByteArray::fromHex("2106")},
                    {std::make_shared<Brake>(), std::make_shared<Yaw>(),
                     std::make_shared<LatG>()},
                    m_model,
                    m_dscBrakeYawLatgFrequency,
                    quint8{15}}},
      location(m_model), m_imu(m_model), m_hasLocation(location.hasLocation()) {
  logger()->setModel(m_model);
  logger()->setHasLocation(location.hasLocation());
  m_requestTimer.setSingleShot(true);
  connect(&m_requestTimer, &QTimer::timeout, this, &Facade::sendRequest);
  responseTimer.setSingleShot(true);
  responseTimer.setInterval(std::chrono::milliseconds{m_responseTimeoutMs});
  connect(&responseTimer, &QTimer::timeout, this, &Facade::responseTimeout);

  m_canLogTimer.setInterval(std::chrono::milliseconds{kCanSnapshotIntervalMs});
  connect(&m_canLogTimer, &QTimer::timeout, this, &Facade::emitCanSnapshot);
  connect(&m_stnCan, &StnCanProtocol::sendRaw, this, &Facade::sendData);
  connect(&m_stnCan, &StnCanProtocol::frameReceived, this,
          &Facade::handleCanFrame);
  connect(&m_stnCan, &StnCanProtocol::errorOccurred, this, &Facade::canError);
  connect(&m_imu, &ImuSensor::calibratedChanged, this,
          &Facade::imuCalibratedChanged);
  connect(&m_imu, &ImuSensor::calibratingChanged, this,
          &Facade::imuCalibratingChanged);
  connect(&m_imu, &ImuSensor::mountOrientationChanged, this,
          &Facade::imuMountOrientationChanged);
  connect(&m_history, &TelemetryHistory::windowSecondsChanged, this,
          &Facade::chartWindowSecondsChanged);
  connect(m_model.get(), &Model::updated, this, [this]() {
    m_history.append(QDateTime::currentMSecsSinceEpoch(), m_model->speed(),
                     m_model->throttle(), m_model->brake());
  });
  updateGpsSpeedSource();
}

Model *Facade::model() { return m_model.get(); }

DataLogger *Facade::logger() { return &m_logger; }

TelemetryHistory *Facade::history() { return &m_history; }

int Facade::chartWindowSeconds() const { return m_history.windowSeconds(); }

int Facade::mode() const { return static_cast<int>(m_mode); }

bool Facade::canMode() const { return m_mode == PtCanStn; }

bool Facade::hasDscBrakeYawLatg() const {
  return m_mode == KlineDs2 && m_dscBrakeYawLatgFrequency > 0;
}

bool Facade::hasBrake() const {
  return hasDscBrakeYawLatg() || m_mode == PtCanStn;
}

bool Facade::hasYaw() const {
  if (hasDscBrakeYawLatg()) {
    return true;
  }
  if (m_mode != PtCanStn) {
    return false;
  }
  if (m_ptCanInertialSource == InertialMk60Can) {
    return true;
  }
  return m_ptCanInertialSource == InertialPhoneImu && m_imu.available();
}

bool Facade::hasLatg() const { return hasYaw(); }

bool Facade::imuAvailable() const { return m_imu.available(); }

int Facade::ptCanInertialSource() const {
  return static_cast<int>(m_ptCanInertialSource);
}

int Facade::imuMountOrientation() const { return m_imu.mountOrientation(); }

bool Facade::imuCalibrated() const { return m_imu.calibrated(); }

bool Facade::imuCalibrating() const { return m_imu.calibrating(); }

void Facade::calibrateImu() { m_imu.calibrate(); }

int Facade::delay() const { return m_delay; }

int Facade::responseTimeoutMs() const { return m_responseTimeoutMs; }

int Facade::latency() const { return m_latency; }

int Facade::throttleAndRPMFrequency() const {
  return m_throttleAndRPMFrequency;
}

int Facade::speedFrequency() const { return m_speedFrequency; }

int Facade::dscOffsetsFrequency() const { return m_dscOffsetsFrequency; }

int Facade::dscSteeringAngleFrequency() const {
  return m_dscSteeringAngleFrequency;
}

int Facade::dscBrakeYawLatgFrequency() const {
  return m_dscBrakeYawLatgFrequency;
}

bool Facade::hasLocation() const { return m_hasLocation; }

bool Facade::useGpsSpeed() const { return location.useGpsSpeed(); }

void Facade::dataReceived(const QByteArray &data) {
  if (!m_connected)
    return;

  if (m_mode == PtCanStn) {
    m_stnCan.processData(data);
    return;
  }

  if (!m_awaitingResponse || index >= requesters.size())
    return;

  buffer += data;
  if (buffer.size() > 255) {
    buffer.clear();
  }

  // Reset response timeout while bytes are actively arriving so a fragmented
  // K-Line response is never cut off mid-frame and collided with a duplicate
  // request on the half-duplex bus.
  if (!data.isEmpty()) {
    responseTimer.start();
  }

  while (const auto message = parser.parse(buffer)) {
    if (isExpectedResponse(requesters.at(index).get_message(),
                           message.value())) {
      m_awaitingResponse = false;
      responseTimer.stop();
      buffer.clear();

      const qint64 now = QDateTime::currentMSecsSinceEpoch();
      setLatency(now - last_response);
      last_response = now;

      requesters.at(index).processResponse(message.value());

      chooseNextRequester();
      if (index < requesters.size()) {
        m_requestTimer.start(delay());
      }
      break;
    }
  }
}

void Facade::sendRequest() {
  if (!m_connected || m_mode == PtCanStn || index >= requesters.size())
    return;

  m_requestTimer.stop();
  buffer.clear();
  m_awaitingResponse = true;
  responseTimer.start();

  emit sendData(requesters.at(index).get_message().serialized);
}

void Facade::connected() {
  m_connected = true;
  m_awaitingResponse = false;
  m_requestTimer.stop();
  responseTimer.stop();
  buffer.clear();
  m_history.clear();
  last_response = QDateTime::currentMSecsSinceEpoch();
  if (m_mode == PtCanStn) {
    m_canDirty = false;
    m_lastCanFrameMs = last_response;
    m_canLogTimer.start();
    updateImuRunningState();
    m_stnCan.start();
    return;
  }

  m_canLogTimer.stop();
  updateImuRunningState();
  index = static_cast<size_t>(-1);
  chooseNextRequester();
  if (index < requesters.size()) {
    m_requestTimer.start(100);
  }
}

void Facade::disconnected() {
  m_connected = false;
  m_awaitingResponse = false;
  m_requestTimer.stop();
  responseTimer.stop();
  m_canLogTimer.stop();
  m_canDirty = false;
  m_imu.stop();
  if (m_mode == PtCanStn) {
    m_stnCan.stop();
  }
  buffer.clear();
}

void Facade::setChartWindowSeconds(int seconds) {
  m_history.setWindowSeconds(seconds);
}

void Facade::setMode(int mode) {
  const Mode next = mode == static_cast<int>(PtCanStn) ? PtCanStn : KlineDs2;
  if (m_mode == next)
    return;

  const bool prevDsc = hasDscBrakeYawLatg();
  m_mode = next;
  updateGpsSpeedSource();
  updateImuRunningState();
  emit modeChanged(static_cast<int>(m_mode));
  if (prevDsc != hasDscBrakeYawLatg()) {
    emit hasDscBrakeYawLatgChanged(hasDscBrakeYawLatg());
  }
  emit telemetryAvailabilityChanged();
}

void Facade::setPtCanInertialSource(int source) {
  PtCanInertialSource next = InertialOff;
  if (source == static_cast<int>(InertialPhoneImu)) {
    next = InertialPhoneImu;
  } else if (source == static_cast<int>(InertialMk60Can)) {
    next = InertialMk60Can;
  }
  if (m_ptCanInertialSource == next)
    return;

  m_ptCanInertialSource = next;
  m_stnCan.setIncludeMk60Inertial(m_ptCanInertialSource == InertialMk60Can);
  updateImuRunningState();
  if (m_mode == PtCanStn) {
    m_model->setYaw(0.0);
    m_model->setLatg(0.0);
  }
  emit ptCanInertialSourceChanged(static_cast<int>(m_ptCanInertialSource));
  emit telemetryAvailabilityChanged();
}

void Facade::setImuMountOrientation(int orientation) {
  m_imu.setMountOrientation(orientation);
}

void Facade::setDelay(int delay) {
  delay = std::max(0, delay);
  if (m_delay == delay)
    return;

  m_delay = delay;
  emit delayChanged(m_delay);
}

void Facade::setResponseTimeoutMs(int responseTimeoutMs) {
  responseTimeoutMs = std::max(100, responseTimeoutMs);
  if (m_responseTimeoutMs == responseTimeoutMs)
    return;

  m_responseTimeoutMs = responseTimeoutMs;
  responseTimer.setInterval(std::chrono::milliseconds{m_responseTimeoutMs});
  emit responseTimeoutMsChanged(m_responseTimeoutMs);
}

void Facade::setLatency(int latency) {
  if (m_latency == latency)
    return;

  m_latency = latency;
  emit latencyChanged(m_latency);
}

void Facade::setThrottleAndRPMFrequency(int throttleAndRPMFrequency) {
  if (m_throttleAndRPMFrequency == throttleAndRPMFrequency)
    return;

  m_throttleAndRPMFrequency = throttleAndRPMFrequency;
  requesters.at(DmeThrottleAndRpm).setFrequency(m_throttleAndRPMFrequency);
  emit throttleAndRPMFrequencyChanged(m_throttleAndRPMFrequency);
  resumeIfIdle();
}

void Facade::setSpeedFrequency(int speedFrequency) {
  if (m_speedFrequency == speedFrequency)
    return;

  m_speedFrequency = speedFrequency;
  requesters.at(DmeSpeed).setFrequency(m_speedFrequency);
  updateGpsSpeedSource();
  emit speedFrequencyChanged(m_speedFrequency);
  resumeIfIdle();
}

void Facade::setDscOffsetsFrequency(int dscOffsetsFrequency) {
  if (m_dscOffsetsFrequency == dscOffsetsFrequency)
    return;

  m_dscOffsetsFrequency = dscOffsetsFrequency;
  requesters.at(DscOffsets).setFrequency(m_dscOffsetsFrequency);
  emit dscOffsetsFrequencyChanged(m_dscOffsetsFrequency);
  resumeIfIdle();
}

void Facade::setDscSteeringAngleFrequency(int dscSteeringAngleFrequency) {
  if (m_dscSteeringAngleFrequency == dscSteeringAngleFrequency)
    return;

  m_dscSteeringAngleFrequency = dscSteeringAngleFrequency;
  requesters.at(DscSteeringAngle).setFrequency(m_dscSteeringAngleFrequency);
  emit dscSteeringAngleFrequencyChanged(m_dscSteeringAngleFrequency);
  resumeIfIdle();
}

void Facade::setDscBrakeYawLatgFrequency(int dscBrakeYawLatgFrequency) {
  if (m_dscBrakeYawLatgFrequency == dscBrakeYawLatgFrequency)
    return;

  const bool prevDsc = hasDscBrakeYawLatg();
  m_dscBrakeYawLatgFrequency = dscBrakeYawLatgFrequency;
  requesters.at(DscBrakeYawLatg).setFrequency(m_dscBrakeYawLatgFrequency);
  emit dscBrakeYawLatgFrequencyChanged(m_dscBrakeYawLatgFrequency);
  if (prevDsc != hasDscBrakeYawLatg()) {
    emit hasDscBrakeYawLatgChanged(hasDscBrakeYawLatg());
    emit telemetryAvailabilityChanged();
  }
  resumeIfIdle();
}

void Facade::responseTimeout() {
  if (!m_connected || m_mode == PtCanStn || !m_awaitingResponse ||
      index >= requesters.size())
    return;

  qDebug() << "response timeout, clearing buffer, retrying new request";
  sendRequest();
}

void Facade::handleCanFrame(const CanFrame &frame) {
  if (!m_connected || m_mode != PtCanStn)
    return;

  const bool useMk60Inertial = (m_ptCanInertialSource == InertialMk60Can);
  if (E46CanDecoder::decode(frame, *m_model, useMk60Inertial)) {
    m_canDirty = true;
    if (frame.id == E46CanDecoder::kIdDme1Rpm) {
      const qint64 now = QDateTime::currentMSecsSinceEpoch();
      setLatency(static_cast<int>(now - m_lastCanFrameMs));
      m_lastCanFrameMs = now;
    }
  }
}

void Facade::emitCanSnapshot() {
  if (m_connected && m_mode == PtCanStn && m_canDirty) {
    m_canDirty = false;
    emit m_model->updated();
  }
}

bool Facade::hasEnabledRequester() const {
  return std::any_of(requesters.begin(), requesters.end(),
                     [](const Requester &r) { return r.isEnabled(); });
}

void Facade::chooseNextRequester() {
  if (!hasEnabledRequester()) {
    index = requesters.size();
    m_awaitingResponse = false;
    m_requestTimer.stop();
    responseTimer.stop();
    return;
  }

  while (true) {
    ++index;
    if (index >= requesters.size()) {
      emit m_model->updated();
      index = 0;
    }

    if (requesters.at(index).shouldRequest())
      break;
  }
}

void Facade::resumeIfIdle() {
  if (m_connected && m_mode == KlineDs2 && index >= requesters.size() &&
      hasEnabledRequester()) {
    index = static_cast<size_t>(-1);
    chooseNextRequester();
    if (index < requesters.size()) {
      m_requestTimer.start(delay());
    }
  }
}

void Facade::updateGpsSpeedSource() {
  // Prefer high-rate PT-CAN front wheel speed (or explicit K-Line DME speed
  // polling) over 1 Hz GPS GroundSpeed so GPS updates keep logging coordinates
  // without overwriting vehicle speed in model->speed().
  location.setUseGpsSpeed(m_mode != PtCanStn && m_speedFrequency <= 0);
}

void Facade::updateImuRunningState() {
  // Phone IMU is used exclusively in PT-CAN mode when selected so it never
  // conflicts with MK60 K-Line or MK60 CAN 0x1F3 inertial data.
  if (m_connected && m_mode == PtCanStn &&
      m_ptCanInertialSource == InertialPhoneImu && m_imu.available()) {
    m_imu.start();
  } else {
    m_imu.stop();
  }
}
