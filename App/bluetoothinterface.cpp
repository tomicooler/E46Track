#include "bluetoothinterface.h"

#include <QBluetoothAddress>
#include <QBluetoothUuid>
#include <QCoreApplication>
#include <QDebug>
#if QT_CONFIG(permissions)
#include <QPermissions>
#endif

BluetoothInterface::BluetoothInterface(QObject *parent)
    : QObject(parent), m_socket(QBluetoothServiceInfo::RfcommProtocol) {
  connect(&m_discovery, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered, this,
          &BluetoothInterface::handleDeviceDiscovered);
  connect(&m_discovery, &QBluetoothDeviceDiscoveryAgent::finished, this,
          &BluetoothInterface::handleDiscoveryFinished);
  connect(&m_discovery, &QBluetoothDeviceDiscoveryAgent::canceled, this,
          &BluetoothInterface::handleDiscoveryFinished);
  connect(&m_discovery, &QBluetoothDeviceDiscoveryAgent::errorOccurred, this,
          &BluetoothInterface::handleDiscoveryError);

  connect(&m_socket, &QBluetoothSocket::connected, this,
          &BluetoothInterface::handleSocketConnected);
  connect(&m_socket, &QBluetoothSocket::disconnected, this,
          &BluetoothInterface::handleSocketDisconnected);
  connect(&m_socket, &QIODevice::readyRead, this,
          &BluetoothInterface::handleSocketReadyRead);
  connect(&m_socket, &QBluetoothSocket::stateChanged, this,
          &BluetoothInterface::handleSocketStateChanged);
  connect(&m_socket, &QBluetoothSocket::errorOccurred, this,
          &BluetoothInterface::handleSocketError);
}

void BluetoothInterface::ensureBluetoothPermission(
    std::function<void()> onGranted) {
#if QT_CONFIG(permissions)
  QBluetoothPermission permission;
  permission.setCommunicationModes(QBluetoothPermission::Access);

  switch (qApp->checkPermission(permission)) {
  case Qt::PermissionStatus::Undetermined:
    qApp->requestPermission(
        permission, this,
        [this, cb = std::move(onGranted)](const QPermission &result) {
          if (result.status() == Qt::PermissionStatus::Granted) {
            cb();
          } else {
            emit displayDialog(
                tr("Bluetooth interface"),
                tr("Bluetooth permission is required to scan and connect."));
          }
        });
    return;
  case Qt::PermissionStatus::Denied:
    emit displayDialog(
        tr("Bluetooth interface"),
        tr("Bluetooth permission denied. Enable it in system settings."));
    return;
  case Qt::PermissionStatus::Granted:
    break;
  }
#endif
  onGranted();
}

void BluetoothInterface::startDiscovery() {
  ensureBluetoothPermission([this]() {
    if (m_discovery.isActive()) {
      m_discovery.stop();
    }
    m_devices.clear();
    emit devicesChanged();

    m_scanning = true;
    emit scanningChanged(true);
    m_discovery.start(QBluetoothDeviceDiscoveryAgent::ClassicMethod);
  });
}

void BluetoothInterface::stopDiscovery() {
  if (m_discovery.isActive()) {
    m_discovery.stop();
  }
  if (m_scanning) {
    m_scanning = false;
    emit scanningChanged(false);
  }
}

void BluetoothInterface::rememberDevice(const QString &name,
                                        const QString &address) {
  const QString trimmedAddr = address.trimmed();
  const QBluetoothAddress btAddr(trimmedAddr);
  if (btAddr.isNull())
    return;

  const QString normalizedAddr = btAddr.toString();
  for (const QVariant &entry : m_devices) {
    if (entry.toMap().value(QStringLiteral("address")).toString() ==
        normalizedAddr)
      return;
  }

  const QString displayName =
      name.trimmed().isEmpty() ? normalizedAddr : name.trimmed();
  QVariantMap item;
  item.insert(QStringLiteral("name"), displayName);
  item.insert(QStringLiteral("address"), normalizedAddr);
  m_devices.prepend(item);
  emit devicesChanged();
}

void BluetoothInterface::connectToDevice(const QString &address) {
  const QString trimmed = address.trimmed();
  const QBluetoothAddress btAddr(trimmed);
  if (btAddr.isNull()) {
    emit displayDialog(tr("Bluetooth interface"),
                       tr("Invalid Bluetooth address: '%1'").arg(trimmed));
    return;
  }

  ensureBluetoothPermission([this, btAddr]() {
    stopDiscovery();
    if (m_socket.isOpen()) {
      m_socket.close();
    }

    qDebug() << "connecting to bluetooth" << btAddr.toString();
    m_socket.connectToService(
        btAddr, QBluetoothUuid(QBluetoothUuid::ServiceClassUuid::SerialPort));
  });
}

void BluetoothInterface::disconnectFromDevice() {
  if (m_socket.state() != QBluetoothSocket::SocketState::UnconnectedState) {
    if (m_protocol == AdapterFramer::StnPtCan && m_socket.isOpen()) {
      m_socket.write("\r");
    }
    m_socket.disconnectFromService();
  }
}

QVariantList BluetoothInterface::devices() const { return m_devices; }

bool BluetoothInterface::scanning() const { return m_scanning; }

bool BluetoothInterface::connecting() const {
  const auto state = m_socket.state();
  return state == QBluetoothSocket::SocketState::ConnectingState ||
         state == QBluetoothSocket::SocketState::ServiceLookupState;
}

bool BluetoothInterface::isConnected() const {
  return m_socket.state() == QBluetoothSocket::SocketState::ConnectedState;
}

int BluetoothInterface::protocol() const {
  return static_cast<int>(m_protocol);
}

void BluetoothInterface::setProtocol(int protocol) {
  const auto next = AdapterFramer::fromInt(protocol);
  if (m_protocol == next)
    return;

  m_protocol = next;
  emit protocolChanged(static_cast<int>(m_protocol));
}

void BluetoothInterface::sendData(const QByteArray &data) {
  if (m_socket.isOpen()) {
    m_socket.write(AdapterFramer::frame(m_protocol, data));
  }
}

void BluetoothInterface::handleDeviceDiscovered(
    const QBluetoothDeviceInfo &device) {
  const QString addr = device.address().toString();
  if (addr.isEmpty())
    return;

  for (const QVariant &entry : m_devices) {
    if (entry.toMap().value(QStringLiteral("address")).toString() == addr)
      return;
  }

  const QString name =
      device.name().isEmpty() ? addr : QString("%1 (%2)").arg(device.name(), addr);
  QVariantMap item;
  item.insert(QStringLiteral("name"), name);
  item.insert(QStringLiteral("address"), addr);
  m_devices.append(item);
  emit devicesChanged();
}

void BluetoothInterface::handleDiscoveryFinished() {
  if (m_scanning) {
    m_scanning = false;
    emit scanningChanged(false);
  }
}

void BluetoothInterface::handleDiscoveryError(
    QBluetoothDeviceDiscoveryAgent::Error error) {
  qDebug() << "bluetooth discovery error" << error << m_discovery.errorString();
  handleDiscoveryFinished();
  emit displayDialog(tr("Bluetooth interface"),
                     tr("Scan error: %1").arg(m_discovery.errorString()));
}

void BluetoothInterface::handleSocketConnected() {
  qDebug() << "bluetooth connected";
  emit connected();
  emit displayDialog(tr("Bluetooth interface"), tr("Connection successful!"));
}

void BluetoothInterface::handleSocketDisconnected() {
  qDebug() << "bluetooth disconnected";
  emit disconnected();
  emit displayDialog(tr("Bluetooth interface"), tr("Connection lost!"));
}

void BluetoothInterface::handleSocketReadyRead() {
  emit dataReceived(m_socket.readAll());
}

void BluetoothInterface::handleSocketStateChanged(
    QBluetoothSocket::SocketState state) {
  emit connectingChanged(
      state == QBluetoothSocket::SocketState::ConnectingState ||
      state == QBluetoothSocket::SocketState::ServiceLookupState);
  emit isConnectedChanged(state ==
                          QBluetoothSocket::SocketState::ConnectedState);
}

void BluetoothInterface::handleSocketError(
    QBluetoothSocket::SocketError error) {
  qDebug() << "bluetooth socket error" << error << m_socket.errorString();
  emit displayDialog(tr("Bluetooth interface"),
                     tr("Error: %1").arg(m_socket.errorString()));
}
