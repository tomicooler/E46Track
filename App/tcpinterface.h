#ifndef TCPINTERFACE_H
#define TCPINTERFACE_H

#include <QObject>
#include <QTcpSocket>

#include "adapterframer.h"

class TCPInterface : public QObject {
  Q_OBJECT

  Q_PROPERTY(bool connecting READ connecting NOTIFY connectingChanged)
  Q_PROPERTY(bool isConnected READ isConnected NOTIFY isConnectedChanged)
  Q_PROPERTY(int protocol READ protocol WRITE setProtocol NOTIFY protocolChanged)

public:
  explicit TCPInterface(QObject *parent = nullptr);

  Q_INVOKABLE void connectToHost(const QString &host, int port);
  Q_INVOKABLE void disconnectFromHost();
  bool connecting() const;
  bool isConnected() const;
  bool lowDelayEnabled();
  int protocol() const;

signals:
  void connected();
  void disconnected();
  void dataReceived(const QByteArray &data);
  void displayDialog(const QString &title, const QString &details);
  void connectingChanged(bool connecting);
  void isConnectedChanged(bool isConnected);
  void protocolChanged(int protocol);

public slots:
  void sendData(const QByteArray &data);
  void setProtocol(int protocol);

protected slots:
  void handleError(QAbstractSocket::SocketError error);
  void handleStateChanged(QAbstractSocket::SocketState state);
  void handleConnected();
  void handleDisconnected();
  void handleReadyRead();

private:
  QTcpSocket m_socket;
  AdapterFramer::Protocol m_protocol{AdapterFramer::DeepObdKline};
};

#endif // TCPINTERFACE_H
