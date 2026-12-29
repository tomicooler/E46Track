#include <QtTest>

#include "facade.h"

class TestFacade : public QObject {
  Q_OBJECT

private slots:
  void fullPollingCycleWithEchoes() {
    Facade facade;
    facade.setDelay(0);

    QSignalSpy sendSpy(&facade, &Facade::sendData);
    QSignalSpy updatedSpy(facade.model(), &Model::updated);

    facade.connected();
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 1, 500);

    // 1. DME throttle+RPM request
    const QByteArray dmeReq = QByteArray::fromHex("12050b031f");
    QCOMPARE(sendSpy.last().at(0).toByteArray(), dmeReq);

    // K-Line echo must be ignored
    facade.dataReceived(dmeReq);
    QCOMPARE(sendSpy.count(), 1);
    QCOMPARE(facade.model()->rpm(), 0.0);

    // Deliver DME response in two fragments
    const QByteArray dmeResp = QByteArray::fromHex(
        "1227a01fe7036606d1094d01e940848c5f2e3c888181a1087100043b043300d000c100"
        "d3505be7");
    facade.dataReceived(dmeResp.left(10));
    QCOMPARE(facade.model()->rpm(), 0.0);
    facade.dataReceived(dmeResp.mid(10));
    QCOMPARE(facade.model()->rpm(), 8167.0);

    // 2. First cycle sends DSC offsets (freq=20 fires on cycle 1)
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 2, 500);
    const QByteArray offsetsReq = QByteArray::fromHex("b829f102210241");
    QCOMPARE(sendSpy.last().at(0).toByteArray(), offsetsReq);
    facade.dataReceived(
        QByteArray::fromHex("b8f1290c6102fb62f680fbc007640000b8"));

    // 3. Next request should be DSC steering
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 3, 500);
    const QByteArray steerReq = QByteArray::fromHex("b829f1032201f5b5");
    QCOMPARE(sendSpy.last().at(0).toByteArray(), steerReq);

    // Send echo + steering response concatenated
    facade.dataReceived(
        steerReq + QByteArray::fromHex("b8f1290c6201f5010110dd8180810000b7"));
    QVERIFY(qAbs(facade.model()->steeringAngle() - 184.365) < 0.001);

    // 4. Next request should be DSC brake/yaw/latG
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 4, 500);
    const QByteArray brakeReq = QByteArray::fromHex("b829f102210645");
    QCOMPARE(sendSpy.last().at(0).toByteArray(), brakeReq);

    facade.dataReceived(
        QByteArray::fromHex("b8f1290f6106ff00c4dc228122acfe46fff8126f"));
    QVERIFY(qAbs(facade.model()->brake() - 88.33) < 0.01);

    // Cycle wraps around and emits Model::updated()
    QCOMPARE(updatedSpy.count(), 1);
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 5, 500);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), dmeReq);

    // On cycle 2, DSC offsets (freq=20) is skipped -> goes straight to steering
    facade.dataReceived(dmeResp);
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 6, 500);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), steerReq);
  }

  void responseTimeoutRetriesCurrentRequest() {
    Facade facade;
    facade.setDelay(0);
    QSignalSpy sendSpy(&facade, &Facade::sendData);

    facade.connected();
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 1, 500);
    const QByteArray firstReq = sendSpy.last().at(0).toByteArray();

    // Feed partial garbage then trigger timeout
    facade.dataReceived(QByteArray::fromHex("1227a0"));
    facade.responseTimeout();

    QCOMPARE(sendSpy.count(), 2);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), firstReq);
  }

  void frequencyPropertiesUpdateAndNotify() {
    Facade facade;
    QSignalSpy speedSpy(&facade, &Facade::speedFrequencyChanged);
    facade.setSpeedFrequency(3);
    QCOMPARE(facade.speedFrequency(), 3);
    QCOMPARE(speedSpy.count(), 1);
    facade.setSpeedFrequency(3);
    QCOMPARE(speedSpy.count(), 1);
  }

  void allDisabledRequestersDoNotHangAndResumeWhenReenabled() {
    Facade facade;
    facade.setDelay(0);
    facade.setThrottleAndRPMFrequency(0);
    facade.setSpeedFrequency(0);
    facade.setDscOffsetsFrequency(0);
    facade.setDscSteeringAngleFrequency(0);
    facade.setDscBrakeYawLatgFrequency(0);

    QSignalSpy sendSpy(&facade, &Facade::sendData);
    QSignalSpy updatedSpy(facade.model(), &Model::updated);

    // Must not hang or emit spurious updates when all requesters are disabled
    facade.connected();
    QTest::qWait(150);
    QCOMPARE(sendSpy.count(), 0);
    QCOMPARE(updatedSpy.count(), 0);

    // Re-enabling a requester while connected resumes polling
    facade.setSpeedFrequency(1);
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 1, 500);
    QCOMPARE(sendSpy.last().at(0).toByteArray(),
             QByteArray::fromHex("12050b130f"));
  }

  void delayClampsNegativeAndNotifies() {
    Facade facade;
    QSignalSpy spy(&facade, &Facade::delayChanged);

    facade.setDelay(10);
    QCOMPARE(facade.delay(), 10);
    QCOMPARE(spy.count(), 1);

    facade.setDelay(10);
    QCOMPARE(spy.count(), 1);

    facade.setDelay(-25);
    QCOMPARE(facade.delay(), 0);
    QCOMPARE(spy.count(), 2);
  }

  void responseTimeoutDefaultClampingAndAutoRetry() {
    Facade facade;
    QCOMPARE(facade.responseTimeoutMs(), 500);

    QSignalSpy timeoutPropSpy(&facade, &Facade::responseTimeoutMsChanged);
    facade.setResponseTimeoutMs(20);
    QCOMPARE(facade.responseTimeoutMs(), 100);
    QCOMPARE(timeoutPropSpy.count(), 1);

    facade.setDelay(0);
    QSignalSpy sendSpy(&facade, &Facade::sendData);
    facade.connected();
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 1, 500);
    const QByteArray firstReq = sendSpy.last().at(0).toByteArray();

    // Without any response, the 100 ms timer retries automatically
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 2, 500);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), firstReq);
  }
};

QTEST_MAIN(TestFacade)
#include "test_facade.moc"
