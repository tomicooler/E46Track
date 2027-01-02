#include "stncanprotocol.h"

#include <QDebug>

#include <algorithm>
#include <cctype>

namespace {

bool isHexDigit(char c) {
  return std::isxdigit(static_cast<unsigned char>(c)) != 0;
}

} // namespace

StnCanProtocol::StnCanProtocol(QObject *parent) : QObject(parent) {
  rebuildInitCommands();
  m_initTimer.setSingleShot(true);
  m_initTimer.setInterval(m_initTimeoutMs);
  connect(&m_initTimer, &QTimer::timeout, this,
          &StnCanProtocol::handleInitTimeout);
}

void StnCanProtocol::rebuildInitCommands() {
  m_initCommands = {
      QByteArrayLiteral("ATWS"),
      QByteArrayLiteral("ATE0"),
      QByteArrayLiteral("ATL0"),
      QByteArrayLiteral("ATS0"),
      QByteArrayLiteral("ATH1"),
      QByteArrayLiteral("ATCAF0"),
      QByteArrayLiteral("ATSP6"),
      QByteArrayLiteral("STFCP"),
      QByteArrayLiteral("STFAP 316,7FF"),
      QByteArrayLiteral("STFAP 329,7FF"),
      QByteArrayLiteral("STFAP 1F0,7FF"),
      QByteArrayLiteral("STFAP 1F5,7FF"),
  };
  if (m_includeMk60Inertial) {
    m_initCommands.append(QByteArrayLiteral("STFAP 1F3,7FF"));
  }
  m_initCommands.append(QByteArrayLiteral("STM"));
}

StnCanProtocol::State StnCanProtocol::state() const { return m_state; }

int StnCanProtocol::initTimeoutMs() const { return m_initTimeoutMs; }

void StnCanProtocol::setInitTimeoutMs(int timeoutMs) {
  m_initTimeoutMs = std::max(50, timeoutMs);
  m_initTimer.setInterval(m_initTimeoutMs);
}

bool StnCanProtocol::includeMk60Inertial() const {
  return m_includeMk60Inertial;
}

void StnCanProtocol::setIncludeMk60Inertial(bool include) {
  if (m_includeMk60Inertial == include) {
    return;
  }
  m_includeMk60Inertial = include;
  rebuildInitCommands();

  if (m_state == State::Monitoring) {
    // Exit active STM first and wait for '>' before re-running the updated
    // STFAP filter list so STOPPED/> isn't consumed as ATWS's prompt.
    m_pendingRestart = true;
    m_buffer.clear();
    m_initTimer.start(m_initTimeoutMs);
    emit sendRaw(QByteArrayLiteral("\r"));
  } else if (m_state == State::Initializing) {
    m_pendingRestart = true;
  }
}

void StnCanProtocol::start() {
  m_pendingRestart = false;
  m_buffer.clear();
  m_initIndex = 0;
  m_state = State::Initializing;
  sendCurrentInitCommand();
}

void StnCanProtocol::stop() {
  const bool wasActive =
      m_state == State::Monitoring || m_state == State::Initializing;
  m_pendingRestart = false;
  m_initTimer.stop();
  m_buffer.clear();
  m_initIndex = 0;
  m_state = State::Idle;
  if (wasActive) {
    emit sendRaw(QByteArrayLiteral("\r"));
  }
}

void StnCanProtocol::processData(const QByteArray &data) {
  if (m_state == State::Idle || m_state == State::Error || data.isEmpty()) {
    return;
  }

  m_buffer.append(data);
  if (m_buffer.size() > 4096) {
    m_buffer.clear();
  }

  if (m_pendingRestart) {
    const int promptPos = m_buffer.indexOf('>');
    if (promptPos < 0) {
      return;
    }
    m_buffer.remove(0, promptPos + 1);
    m_initTimer.stop();
    start();
    return;
  }

  if (m_state == State::Initializing) {
    processInitBuffer();
  } else if (m_state == State::Monitoring) {
    processMonitorBuffer();
  }
}

std::optional<CanFrame> StnCanProtocol::parseLine(const QByteArray &line) {
  QByteArray compact;
  compact.reserve(line.size());
  for (char c : line) {
    if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
      compact.append(c);
    }
  }

  // Standard 11-bit CAN frame with ATH1: 3 hex chars ID + 1..8 data bytes
  // (2..16 hex chars) -> total length 5..19, odd length ((len - 3) even).
  if (compact.size() < 5 || compact.size() > 19 ||
      ((compact.size() - 3) % 2) != 0) {
    return std::nullopt;
  }

  for (char c : compact) {
    if (!isHexDigit(c)) {
      return std::nullopt;
    }
  }

  bool ok = false;
  const quint32 id = compact.left(3).toUInt(&ok, 16);
  if (!ok) {
    return std::nullopt;
  }

  CanFrame frame;
  frame.id = id;
  frame.data = QByteArray::fromHex(compact.mid(3));
  return frame;
}

void StnCanProtocol::sendCurrentInitCommand() {
  if (m_initIndex >= m_initCommands.size()) {
    return;
  }

  const QByteArray &cmd = m_initCommands.at(m_initIndex);
  emit sendRaw(cmd + '\r');

  if (cmd == QByteArrayLiteral("STM")) {
    // STM does not emit a '>' prompt while streaming; we are now monitoring.
    m_initTimer.stop();
    m_state = State::Monitoring;
    emit monitoringStarted();
  } else {
    m_initTimer.start(m_initTimeoutMs);
  }
}

void StnCanProtocol::processInitBuffer() {
  while (m_state == State::Initializing) {
    const int promptPos = m_buffer.indexOf('>');
    if (promptPos < 0) {
      return;
    }

    const QByteArray response = m_buffer.left(promptPos);
    m_buffer.remove(0, promptPos + 1);
    m_initTimer.stop();

    const QByteArray &sentCmd = m_initCommands.at(m_initIndex);
    if (sentCmd.startsWith("STF") && response.contains('?')) {
      m_state = State::Error;
      emit errorOccurred(
          tr("Adapter rejected '%1'. PT-CAN mode requires an STN11xx/STN21xx "
             "adapter (e.g., OBDLink LX/MX+/SX/EX) supporting hardware CAN "
             "filters.")
              .arg(QString::fromLatin1(sentCmd)));
      return;
    }

    ++m_initIndex;
    if (m_initIndex < m_initCommands.size()) {
      sendCurrentInitCommand();
    }
  }

  if (m_state == State::Monitoring && !m_buffer.isEmpty()) {
    processMonitorBuffer();
  }
}

void StnCanProtocol::processMonitorBuffer() {
  bool restartMonitor = false;

  while (!m_buffer.isEmpty()) {
    int sep = -1;
    for (int i = 0; i < m_buffer.size(); ++i) {
      const char c = m_buffer.at(i);
      if (c == '\r' || c == '\n' || c == '>') {
        sep = i;
        break;
      }
    }
    if (sep < 0) {
      break;
    }

    const char sepChar = m_buffer.at(sep);
    const QByteArray line = m_buffer.left(sep);
    m_buffer.remove(0, sep + 1);

    if (sepChar == '>') {
      // An unexpected '>' prompt while monitoring means STM stopped (e.g.
      // after BUFFER FULL or CAN bus glitch); restart STM automatically.
      restartMonitor = true;
    }

    const QByteArray trimmed = line.trimmed();
    if (trimmed.isEmpty()) {
      continue;
    }

    if (trimmed.contains("BUFFER FULL")) {
      qDebug() << "STN CAN adapter reported BUFFER FULL";
      continue;
    }

    if (const auto frame = parseLine(trimmed)) {
      emit frameReceived(*frame);
    }
  }

  if (restartMonitor && m_state == State::Monitoring) {
    qDebug() << "STN CAN monitor exited unexpectedly; restarting STM";
    emit sendRaw(QByteArrayLiteral("STM\r"));
  }
}

void StnCanProtocol::handleInitTimeout() {
  if (m_pendingRestart) {
    start();
    return;
  }
  if (m_state != State::Initializing) {
    return;
  }
  const QByteArray &sentCmd = m_initCommands.at(m_initIndex);
  m_state = State::Error;
  emit errorOccurred(
      tr("Timed out waiting for adapter response to '%1'. Check that your "
         "OBDLink/STN adapter is powered and connected.")
          .arg(QString::fromLatin1(sentCmd)));
}
