#include <QTcpServer>
#include <QTcpSocket>
#include <QtTest>

#include "tcpinterface.h"

class TestTCPInterface : public QObject {
  Q_OBJECT

private slots:
  void framesOutgoingRequestsAndReceivesResponses() {
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));

    QByteArray receivedOnServer;
    QTcpSocket *serverSocket = nullptr;
    connect(&server, &QTcpServer::newConnection, this, [&]() {
      serverSocket = server.nextPendingConnection();
      connect(serverSocket, &QTcpSocket::readyRead, this, [&]() {
        receivedOnServer += serverSocket->readAll();
      });
    });

    TCPInterface client;
    QSignalSpy connectedSpy(&client, &TCPInterface::connected);
    QSignalSpy dataSpy(&client, &TCPInterface::dataReceived);

    client.connectToHost("127.0.0.1", server.serverPort());
    QTRY_COMPARE_WITH_TIMEOUT(connectedSpy.count(), 1, 2000);
    QVERIFY(serverSocket != nullptr);
    QVERIFY(client.lowDelayEnabled());

    const QByteArray payload = QByteArray::fromHex("12050b031f");
    client.sendData(payload);

    // Expected frame: 9-byte header + 1-byte length + payload + 8-bit sum
    QByteArray expected = QByteArray::fromHex("000212c02100003c00");
    expected += static_cast<quint8>(payload.size());
    expected += payload;
    char sum = 0;
    for (char b : expected) {
      sum += b;
    }
    expected += sum;

    QTRY_COMPARE_WITH_TIMEOUT(receivedOnServer, expected, 2000);

    // Server sends raw DS2 response back
    const QByteArray response =
        QByteArray::fromHex("b8f1290c6102fb62f680fbc007640000b8");
    serverSocket->write(response);
    serverSocket->flush();

    QTRY_COMPARE_WITH_TIMEOUT(dataSpy.count(), 1, 2000);
    QCOMPARE(dataSpy.at(0).at(0).toByteArray(), response);

    // Switching protocol to RawKline sends unframed payload
    receivedOnServer.clear();
    client.setProtocol(AdapterFramer::RawKline);
    QCOMPARE(client.protocol(), static_cast<int>(AdapterFramer::RawKline));
    client.sendData(payload);
    QTRY_COMPARE_WITH_TIMEOUT(receivedOnServer, payload, 2000);

    // Disconnect updates state and emits disconnected()
    QSignalSpy disconnectedSpy(&client, &TCPInterface::disconnected);
    QVERIFY(client.isConnected());
    client.disconnectFromHost();
    QTRY_COMPARE_WITH_TIMEOUT(disconnectedSpy.count(), 1, 2000);
    QVERIFY(!client.isConnected());
  }
};

QTEST_MAIN(TestTCPInterface)
#include "test_tcpinterface.moc"
