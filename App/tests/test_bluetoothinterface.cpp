#include <QtTest>

#include "bluetoothinterface.h"

class TestBluetoothInterface : public QObject {
  Q_OBJECT

private slots:
  void defaultsAndProtocolSelection() {
    BluetoothInterface bt;
    QCOMPARE(bt.protocol(), static_cast<int>(AdapterFramer::DeepObdKline));
    QVERIFY(!bt.scanning());
    QVERIFY(!bt.connecting());
    QVERIFY(!bt.isConnected());
    QVERIFY(bt.devices().isEmpty());

    QSignalSpy protoSpy(&bt, &BluetoothInterface::protocolChanged);
    bt.setProtocol(AdapterFramer::RawKline);
    QCOMPARE(bt.protocol(), static_cast<int>(AdapterFramer::RawKline));
    QCOMPARE(protoSpy.count(), 1);

    // Same value -> no duplicate signal
    bt.setProtocol(AdapterFramer::RawKline);
    QCOMPARE(protoSpy.count(), 1);
  }

  void invalidAddressReportsErrorDialog() {
    BluetoothInterface bt;
    QSignalSpy dialogSpy(&bt, &BluetoothInterface::displayDialog);

    bt.connectToDevice("not-a-mac-address");
    QCOMPARE(dialogSpy.count(), 1);
    QVERIFY(!bt.connecting());
    QVERIFY(!bt.isConnected());
  }

  void disconnectWhenUnconnectedIsSafeNoOp() {
    BluetoothInterface bt;
    QSignalSpy disconnectedSpy(&bt, &BluetoothInterface::disconnected);
    bt.disconnectFromDevice();
    bt.stopDiscovery();
    QCOMPARE(disconnectedSpy.count(), 0);
    QVERIFY(!bt.isConnected());
  }
};

QTEST_MAIN(TestBluetoothInterface)
#include "test_bluetoothinterface.moc"
