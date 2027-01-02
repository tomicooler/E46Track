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

    // Grouped order: DME throttle+RPM -> (Speed disabled by default) ->
    // DSC offsets (freq=20 fires first on cycle 1 before steering/brake) ->
    // DSC steering -> DSC brake/yaw/latG.
    const QByteArray dmeReq = QByteArray::fromHex("12050b031f");
    const QByteArray dmeResp = QByteArray::fromHex(
        "1227a01fe7036606d1094d01e940848c5f2e3c888181a1087100043b043300d000c100"
        "d3505be7");
    const QByteArray offsetsReq = QByteArray::fromHex("b829f102210241");
    const QByteArray offsetsResp =
        QByteArray::fromHex("b8f1290c6102fb62f680fbc007640000b8");
    const QByteArray steerReq = QByteArray::fromHex("b829f1032201f5b5");
    const QByteArray steerResp =
        QByteArray::fromHex("b8f1290c6201f5010110dd8180810000b7");
    const QByteArray brakeReq = QByteArray::fromHex("b829f102210645");
    const QByteArray brakeResp =
        QByteArray::fromHex("b8f1290f6106ff00c4dc228122acfe46fff8126f");

    // 1. DME throttle+RPM (echo + fragmented response)
    QCOMPARE(sendSpy.last().at(0).toByteArray(), dmeReq);
    facade.dataReceived(dmeReq + dmeResp.left(10));
    QCOMPARE(sendSpy.count(), 1);
    QCOMPARE(facade.model()->rpm(), 0.0);
    facade.dataReceived(dmeResp.mid(10));
    QCOMPARE(facade.model()->rpm(), 8167.0);

    // 2. First cycle sends DSC offsets (freq=20) before steering & brake
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 2, 500);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), offsetsReq);
    facade.dataReceived(offsetsResp);

    // 3. DSC steering (K-Line echo must be ignored, then response parsed)
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 3, 500);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), steerReq);
    facade.dataReceived(steerReq);
    QCOMPARE(sendSpy.count(), 3);
    QCOMPARE(facade.model()->steeringAngle(), 0.0);
    facade.dataReceived(steerResp);
    QVERIFY(qAbs(facade.model()->steeringAngle() - 184.365) < 0.001);

    // 4. DSC brake/yaw/latG
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 4, 500);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), brakeReq);
    facade.dataReceived(brakeResp);
    QVERIFY(qAbs(facade.model()->brake() - 88.33) < 0.01);

    // Cycle wraps around and emits Model::updated()
    QCOMPARE(updatedSpy.count(), 1);
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 5, 500);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), dmeReq);

    // On cycle 2, DSC offsets (freq=20) is skipped -> DME -> steering -> brake
    facade.dataReceived(dmeResp);
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 6, 500);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), steerReq);
    facade.dataReceived(steerResp);
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 7, 500);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), brakeReq);
    facade.dataReceived(brakeResp);
    QCOMPARE(updatedSpy.count(), 2);
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 8, 500);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), dmeReq);
  }

  void ignoresStaleCrossEcuAndDuplicateResponses() {
    Facade facade;
    facade.setDelay(0);
    QSignalSpy sendSpy(&facade, &Facade::sendData);

    const QByteArray dmeReq = QByteArray::fromHex("12050b031f");
    const QByteArray dmeResp = QByteArray::fromHex(
        "1227a01fe7036606d1094d01e940848c5f2e3c888181a1087100043b043300d000c100"
        "d3505be7");
    const QByteArray offsetsReq = QByteArray::fromHex("b829f102210241");
    const QByteArray dscResp =
        QByteArray::fromHex("b8f1290c6201f5010110dd8180810000b7");

    facade.connected();
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 1, 500);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), dmeReq);

    // Stale DSC response while awaiting DME must be ignored
    facade.dataReceived(dscResp);
    QTest::qWait(30);
    QCOMPARE(sendSpy.count(), 1);

    // Two back-to-back DME responses in one chunk must only advance once
    facade.dataReceived(dmeResp + dmeResp);
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 2, 500);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), offsetsReq);
    QTest::qWait(30);
    QCOMPARE(sendSpy.count(), 2);
  }

  void responseTimerStoppedDuringInterRequestDelay() {
    Facade facade;
    facade.setResponseTimeoutMs(100);
    facade.setDelay(180);
    QSignalSpy sendSpy(&facade, &Facade::sendData);

    const QByteArray dmeResp = QByteArray::fromHex(
        "1227a01fe7036606d1094d01e940848c5f2e3c888181a1087100043b043300d000c100"
        "d3505be7");
    const QByteArray offsetsReq = QByteArray::fromHex("b829f102210241");

    facade.connected();
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 1, 500);

    facade.dataReceived(dmeResp);
    // After 130 ms (> 100 ms responseTimeoutMs, < 180 ms delay), no retry must
    // have fired.
    QTest::qWait(130);
    QCOMPARE(sendSpy.count(), 1);

    // Once delay elapses, the next requester (DSC offsets) is sent cleanly.
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 2, 500);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), offsetsReq);
  }

  void disconnectCancelsPendingStartupRequest() {
    Facade facade;
    facade.setDelay(0);
    QSignalSpy sendSpy(&facade, &Facade::sendData);

    facade.connected();
    facade.disconnected();
    QTest::qWait(150);
    QCOMPARE(sendSpy.count(), 0);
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

  void gpsSpeedDisabledWhenDmeSpeedOrPtCanEnabled() {
    Facade facade;
    // Default K-Line mode with DME speed polling off -> GPS speed enabled
    QVERIFY(facade.useGpsSpeed());

    // Enabling DME speed polling suppresses GPS speed overwrites
    facade.setSpeedFrequency(1);
    QVERIFY(!facade.useGpsSpeed());

    facade.setSpeedFrequency(2);
    QVERIFY(!facade.useGpsSpeed());

    // Turning DME speed polling back off re-enables GPS speed
    facade.setSpeedFrequency(0);
    QVERIFY(facade.useGpsSpeed());

    // PT-CAN mode always suppresses GPS speed regardless of speedFrequency
    facade.setMode(Facade::PtCanStn);
    QVERIFY(!facade.useGpsSpeed());

    // Switching back to K-Line restores GPS speed when DME speed is off
    facade.setMode(Facade::KlineDs2);
    QVERIFY(facade.useGpsSpeed());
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
    QCOMPARE(facade.responseTimeoutMs(), 2000);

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

  void incomingPartialChunksResetResponseTimeout() {
    Facade facade;
    facade.setDelay(0);
    facade.setResponseTimeoutMs(120);
    QSignalSpy sendSpy(&facade, &Facade::sendData);

    const QByteArray dmeResp = QByteArray::fromHex(
        "1227a01fe7036606d1094d01e940848c5f2e3c888181a1087100043b043300d000c100"
        "d3505be7");

    facade.connected();
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 1, 500);

    // Feed 3 chunks spaced 70 ms apart (total 140 ms > 120 ms timeout):
    // resetting responseTimer on each chunk must prevent premature retry.
    QTest::qWait(70);
    facade.dataReceived(dmeResp.left(12));
    QTest::qWait(70);
    facade.dataReceived(dmeResp.mid(12, 12));
    QCOMPARE(sendSpy.count(), 1);

    facade.dataReceived(dmeResp.mid(24));
    QCOMPARE(facade.model()->rpm(), 8167.0);
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 2, 500);
  }

  void disconnectedStopsTimerAndPolling() {
    Facade facade;
    facade.setDelay(0);
    facade.setResponseTimeoutMs(100);
    QSignalSpy sendSpy(&facade, &Facade::sendData);

    facade.connected();
    QTRY_COMPARE_WITH_TIMEOUT(sendSpy.count(), 1, 500);

    facade.disconnected();
    QTest::qWait(200);
    QCOMPARE(sendSpy.count(), 1);
  }

  void ptCanModeHandshakesDecodesAndPacesSnapshots() {
    Facade facade;
    QSignalSpy modeSpy(&facade, &Facade::modeChanged);
    QSignalSpy sendSpy(&facade, &Facade::sendData);
    QSignalSpy updatedSpy(facade.model(), &Model::updated);

    QVERIFY(!facade.canMode());
    QVERIFY(facade.hasDscBrakeYawLatg());
    QVERIFY(facade.hasBrake());
    QVERIFY(facade.hasYaw());
    QVERIFY(facade.hasLatg());
    QSignalSpy dscAvailSpy(&facade, &Facade::hasDscBrakeYawLatgChanged);
    QSignalSpy telemSpy(&facade, &Facade::telemetryAvailabilityChanged);
    facade.setMode(Facade::PtCanStn);
    QVERIFY(facade.canMode());
    QVERIFY(!facade.hasDscBrakeYawLatg());
    QVERIFY(facade.hasBrake());
    QCOMPARE(facade.ptCanInertialSource(),
             static_cast<int>(Facade::InertialPhoneImu));
    QCOMPARE(facade.hasYaw(), facade.imuAvailable());
    QCOMPARE(facade.hasLatg(), facade.hasYaw());
    QCOMPARE(modeSpy.count(), 1);
    QCOMPARE(dscAvailSpy.count(), 1);
    QCOMPARE(telemSpy.count(), 1);

    QSignalSpy inertialSourceSpy(&facade, &Facade::ptCanInertialSourceChanged);
    QSignalSpy imuMountSpy(&facade, &Facade::imuMountOrientationChanged);
    facade.setPtCanInertialSource(Facade::InertialOff);
    QCOMPARE(facade.ptCanInertialSource(),
             static_cast<int>(Facade::InertialOff));
    QVERIFY(!facade.hasYaw());
    QVERIFY(!facade.hasLatg());
    QCOMPARE(inertialSourceSpy.count(), 1);

    facade.setPtCanInertialSource(Facade::InertialMk60Can);
    QCOMPARE(facade.ptCanInertialSource(),
             static_cast<int>(Facade::InertialMk60Can));
    QVERIFY(facade.hasYaw());
    QVERIFY(facade.hasLatg());
    QCOMPARE(inertialSourceSpy.count(), 2);

    facade.setImuMountOrientation(ImuProcessor::FlatScreenUp);
    QCOMPARE(facade.imuMountOrientation(),
             static_cast<int>(ImuProcessor::FlatScreenUp));
    QCOMPARE(imuMountSpy.count(), 1);

    facade.connected();
    QCOMPARE(sendSpy.count(), 1);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), QByteArrayLiteral("ATWS\r"));

    // Walk through all 13 AT/ST init commands (including STFAP 1F3,7FF)
    for (int i = 0; i < 13; ++i) {
      facade.dataReceived(QByteArrayLiteral("OK\r>"));
    }
    QCOMPARE(sendSpy.last().at(0).toByteArray(), QByteArrayLiteral("STM\r"));

    // No CAN frames decoded yet -> 50 Hz snapshot timer must not emit updated()
    QTest::qWait(40);
    QCOMPARE(updatedSpy.count(), 0);

    // Feed all 5 E46 PT-CAN IDs:
    //  0x316: RPM 3200 (LE 00 50)
    //  0x329: Throttle 100% (0xFE -> 3.94 V) + Brake switch pressed (B6 = 0x01)
    //  0x1F0: FL 100 km/h (40 06) + FR 104 km/h (80 06) -> avg 102 km/h
    //  0x1F3: MK60 ASC3 real frame C0 82 00 FF 01 7F 00 08 (+0.055 g, -1.0 deg/s)
    //  0x1F5: Steering +90 deg (d0 07)
    facade.dataReceived(
        QByteArrayLiteral("3160516005000000000\r"
                          "3290078000000FE0100\r"
                          "1F040068006800C800C\r"
                          "1F3C08200FF017F0008\r"
                          "1F5D007000000000000\r"));

    QVERIFY(qAbs(facade.model()->rpm() - 3200.0) < 1e-6);
    QVERIFY(qAbs(facade.model()->throttle() - 3.94) < 1e-6);
    QVERIFY(qAbs(facade.model()->brake() - 100.0) < 1e-6);
    QVERIFY(qAbs(facade.model()->speed() - 102.0) < 1e-6);
    QVERIFY(qAbs(facade.model()->latg() - 0.055) < 1e-6);
    QVERIFY(qAbs(facade.model()->yaw() - (-1.0)) < 1e-6);
    QVERIFY(qAbs(facade.model()->steeringAngle() - 90.0) < 1e-6);

    // 50 Hz timer (20 ms) emits exactly one updated() for the batch of frames
    QTRY_COMPARE_WITH_TIMEOUT(updatedSpy.count(), 1, 200);
    QTest::qWait(50);
    QCOMPARE(updatedSpy.count(), 1);
    QCOMPARE(facade.history()->samples().size(), 1);
    QVERIFY(qAbs(facade.history()->samples().last().speedKmh - 102.0) < 1e-6);
    QVERIFY(qAbs(facade.history()->samples().last().throttlePct - 100.0) < 1e-6);
    QVERIFY(qAbs(facade.history()->samples().last().brakeBar - 100.0) < 1e-6);

    // Switching inertial source to Off zeroes yaw/latg and triggers filter
    // restart without 1F3
    facade.setPtCanInertialSource(Facade::InertialOff);
    QVERIFY(qAbs(facade.model()->yaw()) < 1e-6);
    QVERIFY(qAbs(facade.model()->latg()) < 1e-6);
    QCOMPARE(sendSpy.last().at(0).toByteArray(), QByteArrayLiteral("\r"));

    facade.disconnected();
    QCOMPARE(sendSpy.last().at(0).toByteArray(), QByteArrayLiteral("\r"));
  }
};

QTEST_MAIN(TestFacade)
#include "test_facade.moc"
