#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "datalogger.h"
#include "replaymodel.h"

class TestDataLoggerAndReplay : public QObject {
  Q_OBJECT

private slots:
  void initTestCase() {
    QVERIFY(tempHome.isValid());
    qputenv("HOME", tempHome.path().toUtf8());
    qputenv("XDG_CONFIG_HOME", tempHome.path().toUtf8());
    QDir(tempHome.path()).mkpath("Downloads");
  }

  void logsCsvAndReplaysInterpolatedFrames() {
    auto model = std::make_shared<Model>();
    DataLogger logger;
    logger.setModel(model);
    logger.setHasLocation(false);

    logger.setLogging(true);
    QVERIFY(logger.logging());

    model->setSpeed(40.0);
    model->setBrake(0.0);
    model->setSteeringAngle(10.0);
    model->setThrottle(1.5);
    model->setRpm(3000.0);
    model->setYaw(5.0);
    model->setLatg(0.2);
    emit model->updated();

    QTest::qWait(50);

    model->setSpeed(60.0);
    model->setBrake(20.0);
    model->setSteeringAngle(-10.0);
    model->setThrottle(2.5);
    model->setRpm(4000.0);
    model->setYaw(-5.0);
    model->setLatg(-0.2);
    emit model->updated();

    logger.setLogging(false);
    QVERIFY(!logger.logging());

    // Find generated CSV inside isolated temp Downloads directory
    QDir dlDir(ReplayModel().directory().toLocalFile());
    const QStringList files =
        dlDir.entryList({"e46track_*.csv"}, QDir::Files);
    QCOMPARE(files.size(), 1);

    ReplayModel replay;
    QSignalSpy errorSpy(&replay, &ReplayModel::error);
    replay.loadUrl(QUrl::fromLocalFile(dlDir.filePath(files.first())));
    QCOMPARE(errorSpy.count(), 0);
    QVERIFY(replay.size() >= 2);
    QVERIFY(replay.hasSpeed());

    // First frame matches initial sample
    QCOMPARE(replay.index(), 0);
    QCOMPARE(replay.model()->rpm(), 3000.0);
    QCOMPARE(replay.model()->speed(), 40.0);

    // Last frame matches second sample
    replay.setIndex(replay.size() - 1);
    QCOMPARE(replay.model()->rpm(), 4000.0);
    QCOMPARE(replay.model()->speed(), 60.0);

    // Navigation clamping
    replay.setIndex(999999);
    QCOMPARE(replay.index(), replay.size() - 1);
    replay.setIndex(-5);
    QCOMPARE(replay.index(), 0);
    replay.next();
    QCOMPARE(replay.index(), 1);
    replay.prev();
    QCOMPARE(replay.index(), 0);
  }

  void loadsTwelveColumnCsvAndExportsFfmpeg() {
    const QString csvPath = tempHome.filePath("with_gps.csv");
    QFile f(csvPath);
    QVERIFY(f.open(QFile::WriteOnly | QFile::Text));
    f.write(
        "timestamp (milliseconds since epoch),latitude,longitude,altitude,"
        "bearing,speed (kmph),brake (bar),steeringAngle (degree),throttle (V),"
        "rpm,yaw (degree/sec),latg (g)\n"
        "1000,47.5,19.0,120.0,90.0,0.0,10.0,0.0,1.0,2000,0.0,0.0\n"
        "1100,47.6,19.1,121.0,95.0,0.0,30.0,40.0,3.0,4000,20.0,0.6\n");
    f.close();

    ReplayModel replay;
    QSignalSpy errorSpy(&replay, &ReplayModel::error);
    replay.loadUrl(QUrl::fromLocalFile(csvPath));
    QCOMPARE(errorSpy.count(), 0);
    QVERIFY(!replay.hasSpeed());
    // 100 ms gap at 60 fps -> 6 intervals -> 5 intermediate frames + 2 endpoints
    // = 7 frames (timestamps 1000, 1017, 1033, 1050, 1067, 1083, 1100; no dupe)
    QCOMPARE(replay.size(), 7);
    // Verify GPS fields are populated on replay model
    QCOMPARE(replay.model()->latitude(), 47.5);
    QCOMPARE(replay.model()->longitude(), 19.0);
    QCOMPARE(replay.model()->altitude(), 120.0);
    QCOMPARE(replay.model()->bearing(), 90.0);

    // Check intermediate timestamps and interpolated values have no drift or dupes
    replay.setIndex(1);
    QCOMPARE(replay.model()->timestamp(), 1017);
    QVERIFY(qAbs(replay.model()->rpm() - (2000.0 + 2000.0 / 6.0)) < 1e-3);
    replay.setIndex(3);
    QCOMPARE(replay.model()->timestamp(), 1050);
    QVERIFY(qAbs(replay.model()->rpm() - 3000.0) < 1e-6);
    QCOMPARE(replay.history()->samples().size(), 4);
    QCOMPARE(replay.history()->samples().last().timestampMs, 1050);
    replay.setIndex(5);
    QCOMPARE(replay.model()->timestamp(), 1083);
    QVERIFY(qAbs(replay.model()->rpm() - (2000.0 + 10000.0 / 6.0)) < 1e-3);
    replay.setIndex(6);
    QCOMPARE(replay.model()->timestamp(), 1100);
    QCOMPARE(replay.model()->rpm(), 4000.0);

    const QString exportDir = replay.exportDirectory();
    QVERIFY(QDir(exportDir).exists());
    replay.writeFFmpegHelper();
    QVERIFY(QFile::exists(exportDir + "/ffmpeg.sh"));

    replay.setIndex(0);
    replay.currentFrameExported("0000000000.png");
    replay.setIndex(1);
    replay.currentFrameExported("0000000001.png");

    QFile concatFile(exportDir + "/input.txt");
    QVERIFY(concatFile.open(QFile::ReadOnly | QFile::Text));
    const QString content = QString::fromUtf8(concatFile.readAll());
    QVERIFY(content.contains("file '0000000000.png'"));
    QVERIFY(content.contains("duration "));
    QVERIFY(content.contains("file '0000000001.png'"));
  }

  void rejectsMalformedAndEmptyCsv() {
    ReplayModel replay;
    QSignalSpy errorSpy(&replay, &ReplayModel::error);

    const QString badPath = tempHome.filePath("bad.csv");
    QFile bad(badPath);
    QVERIFY(bad.open(QFile::WriteOnly | QFile::Text));
    bad.write("header\n1,2,3\n");
    bad.close();

    replay.loadUrl(QUrl::fromLocalFile(badPath));
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(replay.size(), 0);

    const QString emptyPath = tempHome.filePath("empty.csv");
    QFile empty(emptyPath);
    QVERIFY(empty.open(QFile::WriteOnly | QFile::Text));
    empty.write("header\n");
    empty.close();

    replay.loadUrl(QUrl::fromLocalFile(emptyPath));
    QCOMPARE(errorSpy.count(), 2);
    QCOMPARE(replay.size(), 0);
  }

  void ignoresTrailingBlankLinesAndGuardsZeroIndexExport() {
    const QString csvPath = tempHome.filePath("single_with_blank.csv");
    QFile f(csvPath);
    QVERIFY(f.open(QFile::WriteOnly | QFile::Text));
    f.write("header\n1000,0,0,0,1.0,1500,0,0\n\n");
    f.close();

    ReplayModel replay;
    QSignalSpy errorSpy(&replay, &ReplayModel::error);
    replay.loadUrl(QUrl::fromLocalFile(csvPath));
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(replay.size(), 1);

    // Calling currentFrameExported twice at index 0 must not read index -1
    const QString exportDir = replay.exportDirectory();
    QVERIFY(QDir(exportDir).exists());
    replay.writeFFmpegHelper();
    replay.currentFrameExported("0000000000.png");
    replay.currentFrameExported("0000000001.png");
    QVERIFY(QFile::exists(exportDir + "/input.txt"));
  }

  void dataLoggerIgnoresLoggingWithoutModel() {
    DataLogger logger;
    logger.setLogging(true);
    QVERIFY(!logger.logging());
  }

  void interpolatesOneSecondAt60FpsWithoutDriftAndWrapsBearing() {
    const QString csvPath = tempHome.filePath("one_second_wrap.csv");
    QFile f(csvPath);
    QVERIFY(f.open(QFile::WriteOnly | QFile::Text));
    f.write(
        "timestamp,lat,lon,alt,bearing,speed,brake,steer,throttle,rpm,yaw,latg\n"
        "1000,47.0,19.0,100.0,355.0,50.0,0.0,-30.0,1.0,2000,-10.0,-0.5\n"
        "2000,48.0,20.0,110.0,5.0,110.0,60.0,30.0,4.0,8000,10.0,0.5\n");
    f.close();

    ReplayModel replay;
    QSignalSpy errorSpy(&replay, &ReplayModel::error);
    replay.loadUrl(QUrl::fromLocalFile(csvPath));
    QCOMPARE(errorSpy.count(), 0);
    // 1000 ms at 60 fps = 60 intervals -> 61 frames total (0..60)
    QCOMPARE(replay.size(), 61);

    // Exact midpoint (frame 30): 1500 ms, bearing crosses 0 deg (355 -> 5)
    replay.setIndex(30);
    QCOMPARE(replay.model()->timestamp(), 1500);
    QVERIFY(qAbs(replay.model()->rpm() - 5000.0) < 1e-6);
    QVERIFY(qAbs(replay.model()->speed() - 80.0) < 1e-6);
    QVERIFY(qAbs(replay.model()->steeringAngle() - 0.0) < 1e-6);
    QVERIFY(replay.model()->bearing() < 1e-6 ||
            qAbs(replay.model()->bearing() - 360.0) < 1e-6);

    // Penultimate frame (59) must NOT duplicate final endpoint (60)
    replay.setIndex(59);
    QCOMPARE(replay.model()->timestamp(), 1983);
    QVERIFY(qAbs(replay.model()->rpm() - 7900.0) < 1e-6);
    replay.setIndex(60);
    QCOMPARE(replay.model()->timestamp(), 2000);
    QCOMPARE(replay.model()->rpm(), 8000.0);
  }

  void playPauseAdvancesFramesWithoutWarnings() {
    const QString csvPath = tempHome.filePath("short_playback.csv");
    QFile f(csvPath);
    QVERIFY(f.open(QFile::WriteOnly | QFile::Text));
    f.write(
        "timestamp,speed,brake,steer,throttle,rpm,yaw,latg\n"
        "1000,0,0,0,1.0,1500,0,0\n"
        "1034,10,0,0,1.5,2000,0,0\n");
    f.close();

    ReplayModel replay;
    replay.loadUrl(QUrl::fromLocalFile(csvPath));
    QCOMPARE(replay.size(), 3);
    QCOMPARE(replay.index(), 0);

    replay.playPause();
    QTRY_COMPARE_WITH_TIMEOUT(replay.index(), 2, 1000);
  }

  void detectsPresenceOfBrakeYawAndLatgChannels() {
    // PT-CAN style CSV: speed/steering/throttle/rpm present, DSC channels 0
    const QString ptCanPath = tempHome.filePath("ptcan_only.csv");
    QFile f1(ptCanPath);
    QVERIFY(f1.open(QFile::WriteOnly | QFile::Text));
    f1.write("timestamp,speed,brake,steer,throttle,rpm,yaw,latg\n"
             "1000,110.0,0.0,25.0,2.5,4500,0.0,0.0\n"
             "1020,112.0,0.0,26.0,2.6,4600,0.0,0.0\n");
    f1.close();

    ReplayModel replay;
    replay.loadUrl(QUrl::fromLocalFile(ptCanPath));
    QVERIFY(replay.hasSpeed());
    QVERIFY(!replay.hasBrake());
    QVERIFY(!replay.hasYaw());
    QVERIFY(!replay.hasLatg());

    // PT-CAN + Phone IMU CSV: yaw & latg populated from phone IMU, brake is 0
    const QString ptCanImuPath = tempHome.filePath("ptcan_with_imu.csv");
    QFile fImu(ptCanImuPath);
    QVERIFY(fImu.open(QFile::WriteOnly | QFile::Text));
    fImu.write("timestamp,speed,brake,steer,throttle,rpm,yaw,latg\n"
               "1000,110.0,0.0,25.0,2.5,4500,12.5,0.45\n"
               "1020,112.0,0.0,26.0,2.6,4600,13.0,0.48\n");
    fImu.close();

    replay.loadUrl(QUrl::fromLocalFile(ptCanImuPath));
    QVERIFY(replay.hasSpeed());
    QVERIFY(!replay.hasBrake());
    QVERIFY(replay.hasYaw());
    QVERIFY(replay.hasLatg());

    // K-Line CSV with DSC channels populated
    const QString klinePath = tempHome.filePath("kline_full.csv");
    QFile f2(klinePath);
    QVERIFY(f2.open(QFile::WriteOnly | QFile::Text));
    f2.write("timestamp,speed,brake,steer,throttle,rpm,yaw,latg\n"
             "1000,90.0,35.0,-40.0,0.75,3800,-18.5,-0.65\n");
    f2.close();

    replay.loadUrl(QUrl::fromLocalFile(klinePath));
    QVERIFY(replay.hasSpeed());
    QVERIFY(replay.hasBrake());
    QVERIFY(replay.hasYaw());
    QVERIFY(replay.hasLatg());
  }

private:
  QTemporaryDir tempHome;
};

QTEST_MAIN(TestDataLoggerAndReplay)
#include "test_datalogger_replay.moc"
