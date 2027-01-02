#ifndef BLUETOOTHINTERFACE_H
#define BLUETOOTHINTERFACE_H

#include <QBluetoothDeviceDiscoveryAgent>
#include <QBluetoothDeviceInfo>
#include <QBluetoothSocket>
#include <QObject>
#include <QVariantList>

#include <functional>

#include "adapterframer.h"

class BluetoothInterface : public QObject {
  Q_OBJECT

  Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
  Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
  Q_PROPERTY(bool connecting READ connecting NOTIFY connectingChanged)
  Q_PROPERTY(bool isConnected READ isConnected NOTIFY isConnectedChanged)
  Q_PROPERTY(int protocol READ protocol WRITE setProtocol NOTIFY protocolChanged)

public:
  explicit BluetoothInterface(QObject *parent = nullptr);

  Q_INVOKABLE void startDiscovery();
  Q_INVOKABLE void stopDiscovery();
  Q_INVOKABLE void rememberDevice(const QString &name, const QString &address);
  Q_INVOKABLE void connectToDevice(const QString &address);
  Q_INVOKABLE void disconnectFromDevice();

  QVariantList devices() const;
  bool scanning() const;
  bool connecting() const;
  bool isConnected() const;
  int protocol() const;

signals:
  void connected();
  void disconnected();
  void dataReceived(const QByteArray &data);
  void displayDialog(const QString &title, const QString &details);
  void devicesChanged();
  void scanningChanged(bool scanning);
  void connectingChanged(bool connecting);
  void isConnectedChanged(bool isConnected);
  void protocolChanged(int protocol);

public slots:
  void sendData(const QByteArray &data);
  void setProtocol(int protocol);

private slots:
  void handleDeviceDiscovered(const QBluetoothDeviceInfo &device);
  void handleDiscoveryFinished();
  void handleDiscoveryError(QBluetoothDeviceDiscoveryAgent::Error error);
  void handleSocketConnected();
  void handleSocketDisconnected();
  void handleSocketReadyRead();
  void handleSocketStateChanged(QBluetoothSocket::SocketState state);
  void handleSocketError(QBluetoothSocket::SocketError error);

private:
  void ensureBluetoothPermission(std::function<void()> onGranted);

  QBluetoothSocket m_socket;
  QBluetoothDeviceDiscoveryAgent m_discovery;
  QVariantList m_devices;
  AdapterFramer::Protocol m_protocol{AdapterFramer::DeepObdKline};
  bool m_scanning{false};
};

#endif // BLUETOOTHINTERFACE_H
