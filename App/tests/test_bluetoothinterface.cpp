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

    bt.setProtocol(AdapterFramer::StnPtCan);
    QCOMPARE(bt.protocol(), static_cast<int>(AdapterFramer::StnPtCan));
    QCOMPARE(protoSpy.count(), 2);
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

  void rememberDeviceSeedsAndDeduplicatesList() {
    BluetoothInterface bt;
    QSignalSpy devicesSpy(&bt, &BluetoothInterface::devicesChanged);

    // Invalid address is ignored
    bt.rememberDevice("Bad", "not-a-mac");
    QVERIFY(bt.devices().isEmpty());
    QCOMPARE(devicesSpy.count(), 0);

    // Valid address is added
    bt.rememberDevice("DeepOBD (00:11:22:33:44:55)", "00:11:22:33:44:55");
    QCOMPARE(bt.devices().size(), 1);
    QCOMPARE(devicesSpy.count(), 1);
    const auto entry = bt.devices().first().toMap();
    QCOMPARE(entry.value("address").toString(), QString("00:11:22:33:44:55"));
    QCOMPARE(entry.value("name").toString(),
             QString("DeepOBD (00:11:22:33:44:55)"));

    // Duplicate address is ignored
    bt.rememberDevice("Other Name", "00:11:22:33:44:55");
    QCOMPARE(bt.devices().size(), 1);
    QCOMPARE(devicesSpy.count(), 1);
  }
};

QTEST_MAIN(TestBluetoothInterface)
#include "test_bluetoothinterface.moc"
