#include "tcpinterface.h"

#include <QDebug>

TCPInterface::TCPInterface(QObject *parent) : QObject(parent) {
  connect(&m_socket, &QAbstractSocket::errorOccurred, this,
          &TCPInterface::handleError);
  connect(&m_socket, &QAbstractSocket::connected, this,
          &TCPInterface::handleConnected);
  connect(&m_socket, &QAbstractSocket::disconnected, this,
          &TCPInterface::handleDisconnected);
  connect(&m_socket, &QIODevice::readyRead, this,
          &TCPInterface::handleReadyRead);
  connect(&m_socket, &QAbstractSocket::stateChanged, this,
          &TCPInterface::handleStateChanged);
}

void TCPInterface::connectToHost(const QString &host, int port) {
  qDebug() << "host " << host << port;
  if (m_socket.isOpen()) {
    m_socket.close();
  }

  m_socket.connectToHost(host, port);
}

void TCPInterface::disconnectFromHost() {
  if (m_socket.state() != QAbstractSocket::UnconnectedState) {
    if (m_protocol == AdapterFramer::StnPtCan && m_socket.isOpen()) {
      m_socket.write("\r");
      m_socket.flush();
    }
    m_socket.disconnectFromHost();
  }
}

bool TCPInterface::connecting() const {
  return m_socket.state() == QTcpSocket::ConnectingState;
}

bool TCPInterface::isConnected() const {
  return m_socket.state() == QTcpSocket::ConnectedState;
}

bool TCPInterface::lowDelayEnabled() {
  return m_socket.socketOption(QAbstractSocket::LowDelayOption).toInt() == 1;
}

int TCPInterface::protocol() const { return static_cast<int>(m_protocol); }

void TCPInterface::setProtocol(int protocol) {
  const auto next = AdapterFramer::fromInt(protocol);
  if (m_protocol == next)
    return;

  m_protocol = next;
  emit protocolChanged(static_cast<int>(m_protocol));
}

void TCPInterface::sendData(const QByteArray &data) {
  if (m_socket.isOpen()) {
    m_socket.write(AdapterFramer::frame(m_protocol, data));
    m_socket.flush();
  }
}

void TCPInterface::handleError(QAbstractSocket::SocketError error) {
  qDebug() << "error" << error;
  emit displayDialog(tr("Wifi interface"),
                     tr("Error: %1").arg(m_socket.errorString()));
}

void TCPInterface::handleStateChanged(QAbstractSocket::SocketState state) {
  emit connectingChanged(state == QAbstractSocket::ConnectingState);
  emit isConnectedChanged(state == QAbstractSocket::ConnectedState);
}

void TCPInterface::handleConnected() {
  qDebug() << "connected";
  m_socket.setSocketOption(QAbstractSocket::LowDelayOption, 1);
  emit connected();
  emit displayDialog(tr("Wifi interface"), tr("Connection successful!"));
}

void TCPInterface::handleDisconnected() {
  qDebug() << "disconnected";
  emit disconnected();
  emit displayDialog(tr("Wifi interface"), tr("Connection lost!"));
}

void TCPInterface::handleReadyRead() { emit dataReceived(m_socket.readAll()); }
