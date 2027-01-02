#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDebug>
#include <QSet>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <memory>

namespace {

QByteArray encodeStnFrame(quint16 id, const QByteArray &payload) {
  return QByteArray::number(id, 16).toUpper().rightJustified(3, '0') +
         payload.toHex().toUpper() + '\r';
}

void attachKlineHandler(QTcpSocket *socket) {
  static const auto dsc_steering = QByteArray::fromHex("b829f1032201f5b5");
  static const auto dsc_brake = QByteArray::fromHex("b829f102210645");
  static const auto dsc_offsets = QByteArray::fromHex("b829f102210241");
  static const auto motronic_m3_a = QByteArray::fromHex("12050b031f");
  static const auto motronic_m3_b = QByteArray::fromHex("12050b130f");
  static const auto extraFramingHeader =
      QByteArray::fromHex("000212c02100003c00");

  QObject::connect(socket, &QTcpSocket::readyRead, socket, [socket]() {
    auto request = socket->readAll();
    if (request.startsWith(extraFramingHeader)) {
      request = request.mid(extraFramingHeader.size() + 1,
                            request.size() - extraFramingHeader.size() - 1 - 1);
    }

    if (request == motronic_m3_a) {
      socket->write(QByteArray::fromHex(
          "1227a01fe7036606d1094d01e940848c5f2e3c888181a1087100043b043300d000c1"
          "00d3505be7")); // RPM 8167
    } else if (request == motronic_m3_b) {
      socket->write(QByteArray::fromHex(
          "125ea00037037000000f730f560f740f7f0f500f9e0f7a0f7a012a012a012a012a01"
          "2a012a000000007f3c7f1881a200000000000200000000000000000000fb05000000"
          "000000000000000a23127200007276011330000000000000dc")); // 55 km/h
    } else if (request == dsc_steering) {
      socket->write(QByteArray::fromHex(
          "b8f1290c6201f5010110dd8180810000b7")); // angle 184.365
    } else if (request == dsc_brake) {
      socket->write(QByteArray::fromHex(
          "b8f1290f6106ff00c4dc228122acfe46fff8126f")); // brake 88.33
    } else if (request == dsc_offsets) {
      socket->write(QByteArray::fromHex("b8f1290c6102fb62f680fbc007640000b8"));
    }
  });
}

void attachStnCanHandler(QTcpSocket *socket) {
  struct Session {
    QByteArray rxBuffer;
    QSet<quint16> filters;
    bool monitoring{false};
    int tick{0};
    QTimer timer;
  };

  auto session = std::make_shared<Session>();
  session->timer.setInterval(10); // 100 Hz simulated E46 PT-CAN bus

  QObject::connect(&session->timer, &QTimer::timeout, socket,
                   [socket, session]() {
                     if (!session->monitoring) {
                       return;
                     }
                     const double t = session->tick * 0.01;
                     ++session->tick;

                     const auto wants = [&session](quint16 id) {
                       return session->filters.isEmpty() ||
                              session->filters.contains(id);
                     };

                     QByteArray batch;

                     // 0x316 (DME1, 100 Hz): RPM sweeping 2000..7600
                     if (wants(0x316)) {
                       const double rpm = 4800.0 + 2800.0 * std::sin(t * 0.7);
                       const quint16 raw =
                           static_cast<quint16>(std::lround(rpm * 6.4));
                       QByteArray p(8, '\0');
                       p[0] = 0x05;
                       p[2] = static_cast<char>(raw & 0xFF);
                       p[3] = static_cast<char>((raw >> 8) & 0xFF);
                       batch += encodeStnFrame(0x316, p);
                     }

                     // 0x329 (DME2, 100 Hz): Throttle 0..100% + brake switch
                     if (wants(0x329)) {
                       const double pct = 0.5 + 0.5 * std::sin(t * 0.7);
                       const quint8 raw =
                           static_cast<quint8>(std::lround(pct * 254.0));
                       const bool brakeOn = pct < 0.2;
                       QByteArray p(8, '\0');
                       p[1] = static_cast<char>(0xB8); // ~90 C coolant
                       p[5] = static_cast<char>(raw);
                       p[6] = static_cast<char>(brakeOn ? 0x01 : 0x00);
                       batch += encodeStnFrame(0x329, p);
                     }

                     // 0x1F3 (MK60 ASC3, 50 Hz): 10-bit lateral G (B0..B1) and
                     // yaw rate (B4..B5), matching E46 M3 PT-CAN frame layout
                     if ((session->tick % 2) == 0 && wants(0x1F3)) {
                       const double latg = 0.9 * std::sin(t * 1.1);
                       const double yaw = 25.0 * std::sin(t * 1.1);
                       const int latg10 = std::clamp(
                           512 + static_cast<int>(std::lround(latg / 0.005)), 0,
                           1023);
                       const int yaw10 = std::clamp(
                           512 + static_cast<int>(std::lround(yaw / 0.25)), 0,
                           1023);
                       const quint16 latgWord =
                           static_cast<quint16>(latg10 << 6);
                       const quint16 yawWord =
                           static_cast<quint16>((yaw10 << 6) | 0x0001);
                       QByteArray p(8, '\0');
                       p[0] = static_cast<char>(latgWord & 0xFF);
                       p[1] = static_cast<char>((latgWord >> 8) & 0xFF);
                       p[2] = static_cast<char>(0x00);
                       p[3] = static_cast<char>(0xFF);
                       p[4] = static_cast<char>(yawWord & 0xFF);
                       p[5] = static_cast<char>((yawWord >> 8) & 0xFF);
                       p[6] = static_cast<char>(0x00);
                       p[7] = static_cast<char>(0x08);
                       batch += encodeStnFrame(0x1F3, p);
                     }

                     // 0x1F0 (MK60, 50 Hz): 4 wheel speeds (50..160 km/h)
                     if ((session->tick % 2) == 0 && wants(0x1F0)) {
                       const double speedKmh =
                           105.0 + 55.0 * std::sin(t * 0.4);
                       const double delta = 2.0 * std::sin(t * 1.1);
                       const quint16 fl = static_cast<quint16>(
                           std::lround((speedKmh - delta) * 16.0)) &
                                          0x0FFFu;
                       const quint16 fr = static_cast<quint16>(
                           std::lround((speedKmh + delta) * 16.0)) &
                                          0x0FFFu;
                       const quint16 rl = fl;
                       const quint16 rr = fr;
                       QByteArray p(8, '\0');
                       p[0] = static_cast<char>(fl & 0xFF);
                       p[1] = static_cast<char>((fl >> 8) & 0x0F);
                       p[2] = static_cast<char>(fr & 0xFF);
                       p[3] = static_cast<char>((fr >> 8) & 0x0F);
                       p[4] = static_cast<char>(rl & 0xFF);
                       p[5] = static_cast<char>((rl >> 8) & 0x0F);
                       p[6] = static_cast<char>(rr & 0xFF);
                       p[7] = static_cast<char>((rr >> 8) & 0x0F);
                       batch += encodeStnFrame(0x1F0, p);
                     }

                     // 0x1F5 (LWS, 50 Hz): Steering angle -180..+180 deg
                     if ((session->tick % 2) == 0 && wants(0x1F5)) {
                       const double angle = 180.0 * std::sin(t * 1.1);
                       const quint16 mag = static_cast<quint16>(
                           std::lround(std::abs(angle) / 0.045)) &
                                           0x7FFFu;
                       const quint16 raw =
                           angle < 0.0 ? static_cast<quint16>(mag | 0x8000u)
                                       : mag;
                       QByteArray p(8, '\0');
                       p[0] = static_cast<char>(raw & 0xFF);
                       p[1] = static_cast<char>((raw >> 8) & 0xFF);
                       batch += encodeStnFrame(0x1F5, p);
                     }

                     if (!batch.isEmpty()) {
                       socket->write(batch);
                       socket->flush();
                     }
                   });

  QObject::connect(socket, &QTcpSocket::readyRead, socket, [socket, session]() {
    const QByteArray incoming = socket->readAll();
    if (incoming.isEmpty()) {
      return;
    }

    if (session->monitoring) {
      session->monitoring = false;
      session->timer.stop();
      session->rxBuffer.clear();
      socket->write("STOPPED\r\r>");
      socket->flush();
      return;
    }

    session->rxBuffer.append(incoming);
    while (true) {
      int sep = -1;
      for (int i = 0; i < session->rxBuffer.size(); ++i) {
        if (session->rxBuffer.at(i) == '\r' ||
            session->rxBuffer.at(i) == '\n') {
          sep = i;
          break;
        }
      }
      if (sep < 0) {
        break;
      }

      const QByteArray cmd = session->rxBuffer.left(sep).trimmed().toUpper();
      session->rxBuffer.remove(0, sep + 1);
      if (cmd.isEmpty()) {
        continue;
      }

      if (cmd == "ATWS" || cmd == "ATZ") {
        session->filters.clear();
        socket->write("OBDLink LX r4.0\r\r>");
      } else if (cmd == "STFCP") {
        session->filters.clear();
        socket->write("OK\r\r>");
      } else if (cmd.startsWith("STFAP ")) {
        const QByteArray args = cmd.mid(6).trimmed();
        const int comma = args.indexOf(',');
        const QByteArray idHex =
            (comma >= 0 ? args.left(comma) : args).trimmed();
        bool ok = false;
        const quint16 id = idHex.toUShort(&ok, 16);
        if (ok) {
          session->filters.insert(id);
          socket->write("OK\r\r>");
        } else {
          socket->write("?\r\r>");
        }
      } else if (cmd == "STM") {
        session->monitoring = true;
        session->timer.start();
      } else if (cmd.startsWith("AT")) {
        socket->write("OK\r\r>");
      } else {
        socket->write("?\r\r>");
      }
      socket->flush();
    }
  });
}

} // namespace

int main(int argc, char *argv[]) {
  QCoreApplication app(argc, argv);
  app.setApplicationName("TestServer");

  QCommandLineParser parser;
  parser.setApplicationDescription(
      "E46Track mock OBD server (K-Line DS2 or STN PT-CAN)");
  parser.addHelpOption();
  QCommandLineOption canOption(
      QStringLiteral("can"),
      QStringLiteral("Emulate an OBDLink/STN 500 kbps E46 PT-CAN adapter"));
  QCommandLineOption portOption(
      QStringList{QStringLiteral("p"), QStringLiteral("port")},
      QStringLiteral("TCP port to listen on (default: 35000)"),
      QStringLiteral("port"), QStringLiteral("35000"));
  parser.addOption(canOption);
  parser.addOption(portOption);
  parser.process(app);

  const bool canMode = parser.isSet(canOption);
  const quint16 port = parser.value(portOption).toUShort();

  QTcpServer server;
  QObject::connect(&server, &QTcpServer::newConnection, &server,
                   [&server, canMode]() {
                     QTcpSocket *socket = server.nextPendingConnection();
                     QObject::connect(socket, &QAbstractSocket::disconnected,
                                      socket, &QObject::deleteLater);
                     if (canMode) {
                       attachStnCanHandler(socket);
                     } else {
                       attachKlineHandler(socket);
                     }
                   });

  if (!server.listen(QHostAddress::Any, port)) {
    qCritical() << "Failed to listen on port" << port << ":"
                << server.errorString();
    return 1;
  }

  qInfo().noquote() << QString("TestServer listening on port %1 (mode: %2)")
                           .arg(port)
                           .arg(canMode ? "PT-CAN STN" : "K-Line DS2");
  return app.exec();
}
