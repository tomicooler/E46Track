#ifndef STNCANPROTOCOL_H
#define STNCANPROTOCOL_H

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>

#include <optional>

#include "canframe.h"

// Drives an STN11xx / STN21xx OBD adapter (e.g., OBDLink LX / MX+ / SX / EX,
// UniCarScan, vLinker) in passive filtered 500 kbps HS-CAN monitoring mode
// (`STFCP` + `STFAP` hardware pass filters + `STM`) and parses incoming ASCII
// CAN frames into CanFrame structs.
class StnCanProtocol : public QObject {
  Q_OBJECT

public:
  enum class State {
    Idle,
    Initializing,
    Monitoring,
    Error,
  };
  Q_ENUM(State)

  explicit StnCanProtocol(QObject *parent = nullptr);

  State state() const;
  int initTimeoutMs() const;
  void setInitTimeoutMs(int timeoutMs);
  bool includeMk60Inertial() const;
  void setIncludeMk60Inertial(bool include);

  // Starts the AT/ST initialization handshake and enters STM monitoring.
  void start();

  // Exits STM monitoring (sending '\r' if active) and returns to Idle.
  void stop();

  // Feeds raw bytes received from the underlying transport (BT/TCP/Serial).
  void processData(const QByteArray &data);

  // Parses a single ASCII line from an ELM/STN adapter (ATH1, ATS0 or ATS1)
  // into an 11-bit CanFrame. Returns std::nullopt for status/non-frame lines.
  static std::optional<CanFrame> parseLine(const QByteArray &line);

signals:
  void sendRaw(const QByteArray &bytes);
  void frameReceived(const CanFrame &frame);
  void monitoringStarted();
  void errorOccurred(const QString &message);

private slots:
  void handleInitTimeout();

private:
  void rebuildInitCommands();
  void sendCurrentInitCommand();
  void processInitBuffer();
  void processMonitorBuffer();

  QList<QByteArray> m_initCommands;
  bool m_includeMk60Inertial{false};
  bool m_pendingRestart{false};
  int m_initIndex{0};
  State m_state{State::Idle};
  QByteArray m_buffer;
  QTimer m_initTimer;
  int m_initTimeoutMs{2000};
};

#endif // STNCANPROTOCOL_H
