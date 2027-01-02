#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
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
    // Filename must not contain colons (illegal on Android FUSE / FAT / exFAT)
    QVERIFY(!files.first().contains(':'));
    QCOMPARE(logger.currentFilePath(), dlDir.filePath(files.first()));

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
    // 100 ms gap at 30 fps -> 3 intervals -> 2 intermediate frames + 2 endpoints
    // = 4 frames (timestamps 1000, 1033, 1067, 1100; no dupe)
    QCOMPARE(replay.size(), 4);
    // Verify GPS fields are populated on replay model
    QCOMPARE(replay.model()->latitude(), 47.5);
    QCOMPARE(replay.model()->longitude(), 19.0);
    QCOMPARE(replay.model()->altitude(), 120.0);
    QCOMPARE(replay.model()->bearing(), 90.0);

    // Check intermediate timestamps and interpolated values have no drift or dupes
    replay.setIndex(1);
    QCOMPARE(replay.model()->timestamp(), 1033);
    QVERIFY(qAbs(replay.model()->rpm() - (2000.0 + 2000.0 * 0.33)) < 1e-3);
    replay.setIndex(2);
    QCOMPARE(replay.model()->timestamp(), 1067);
    QVERIFY(qAbs(replay.model()->rpm() - (2000.0 + 2000.0 * 0.67)) < 1e-3);
    QCOMPARE(replay.history()->samples().size(), 3);
    QCOMPARE(replay.history()->samples().last().timestampMs, 1067);
    replay.setIndex(3);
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

  void interpolatesOneSecondAt30FpsWithoutDriftAndWrapsBearing() {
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
    // 1000 ms at 30 fps = 30 intervals -> 31 frames total (0..30)
    QCOMPARE(replay.size(), 31);

    // Exact midpoint (frame 15): 1500 ms, bearing crosses 0 deg (355 -> 5)
    replay.setIndex(15);
    QCOMPARE(replay.model()->timestamp(), 1500);
    QVERIFY(qAbs(replay.model()->rpm() - 5000.0) < 1e-6);
    QVERIFY(qAbs(replay.model()->speed() - 80.0) < 1e-6);
    QVERIFY(qAbs(replay.model()->steeringAngle() - 0.0) < 1e-6);
    QVERIFY(replay.model()->bearing() < 1e-6 ||
            qAbs(replay.model()->bearing() - 360.0) < 1e-6);

    // Penultimate frame (29) must NOT duplicate final endpoint (30)
    replay.setIndex(29);
    QCOMPARE(replay.model()->timestamp(), 1967);
    QVERIFY(qAbs(replay.model()->rpm() - (2000.0 + 6000.0 * 0.967)) < 1e-3);
    replay.setIndex(30);
    QCOMPARE(replay.model()->timestamp(), 2000);
    QCOMPARE(replay.model()->rpm(), 8000.0);
  }

  void downsamples50HzPtCanCsvToExact30Fps() {
    const QString csvPath = tempHome.filePath("ptcan_50hz.csv");
    QFile f(csvPath);
    QVERIFY(f.open(QFile::WriteOnly | QFile::Text));
    f.write("timestamp,speed,brake,steer,throttle,rpm,yaw,latg\n");
    for (int i = 0; i <= 50; ++i) {
      // 50 Hz (every 20 ms) over 1000 ms: RPM ramps linearly 2000 -> 7000
      f.write(QStringLiteral("%1,%2,0,0,2.0,%3,0,0\n")
                  .arg(1000 + i * 20)
                  .arg(50.0 + i)
                  .arg(2000.0 + i * 100.0)
                  .toUtf8());
    }
    f.close();

    ReplayModel replay;
    replay.loadUrl(QUrl::fromLocalFile(csvPath));
    // 1000 ms at 30 fps -> 31 uniform frames (not 51 raw rows)
    QCOMPARE(replay.size(), 31);
    replay.setIndex(0);
    QCOMPARE(replay.model()->timestamp(), 1000);
    QCOMPARE(replay.model()->rpm(), 2000.0);
    replay.setIndex(15);
    QCOMPARE(replay.model()->timestamp(), 1500);
    QVERIFY(qAbs(replay.model()->rpm() - 4500.0) < 1e-6);
    replay.setIndex(30);
    QCOMPARE(replay.model()->timestamp(), 2000);
    QCOMPARE(replay.model()->rpm(), 7000.0);
  }

  void playPauseAdvancesFramesWithoutWarnings() {
    const QString csvPath = tempHome.filePath("short_playback.csv");
    QFile f(csvPath);
    QVERIFY(f.open(QFile::WriteOnly | QFile::Text));
    f.write(
        "timestamp,speed,brake,steer,throttle,rpm,yaw,latg\n"
        "1000,0,0,0,1.0,1500,0,0\n"
        "1067,10,0,0,1.5,2000,0,0\n");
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

  void exportsUncompressedZipWithChunkedDirsWebmAndNoLooseFiles() {
    const QString csvPath = tempHome.filePath("zip_export.csv");
    QFile f(csvPath);
    QVERIFY(f.open(QFile::WriteOnly | QFile::Text));
    f.write("timestamp,speed,brake,steer,throttle,rpm,yaw,latg\n"
            "1000,50,0,0,1.5,3000,0,0\n"
            "1134,60,10,5,2.0,3500,2,0.1\n");
    f.close();

    ReplayModel replay;
    QSignalSpy errorSpy(&replay, &ReplayModel::error);
    QSignalSpy finishedSpy(&replay, &ReplayModel::exportFinished);
    QSignalSpy progressSpy(&replay, &ReplayModel::exportProgressChanged);
    replay.loadUrl(QUrl::fromLocalFile(csvPath));
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(replay.size(), 5);
    replay.setFramesPerDirectory(2);

    QTemporaryDir zipDir;
    QVERIFY(zipDir.isValid());
    const QString zipPath = zipDir.filePath("bundle.zip");

    QVERIFY(replay.startZipExportToFile(zipPath, 400, 200, true, true));
    QCOMPARE(replay.exportTotalFrames(), 5);

    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
    QVERIFY(!replay.exporting());
    QCOMPARE(replay.exportCurrentFrame(), 5);
    QCOMPARE(replay.exportProgress(), 1.0);
    QCOMPARE(replay.lastExportPath(), zipPath);
    QVERIFY(progressSpy.count() >= 1);
    QCOMPARE(errorSpy.count(), 0);

    // No loose PNG, input.txt, or ffmpeg.sh files should exist next to the ZIP
    QCOMPARE(QDir(zipDir.path()).entryList(QDir::Files),
             QStringList{"bundle.zip"});

    // Validate the generated uncompressed ZIP contents with Python zipfile
    QProcess py;
    py.start(QStringLiteral("python3"),
             {QStringLiteral("-c"),
              QStringLiteral(
                  "import sys, zipfile\n"
                  "with zipfile.ZipFile(sys.argv[1], 'r') as z:\n"
                  "    assert z.testzip() is None\n"
                  "    expected = [\n"
                  "        '0001/0000000000.png',\n"
                  "        '0001/0000000001.png',\n"
                  "        '0002/0000000002.png',\n"
                  "        '0002/0000000003.png',\n"
                  "        '0003/0000000004.png',\n"
                  "        'input.txt',\n"
                  "        'ffmpeg.sh',\n"
                  "    ]\n"
                  "    assert z.namelist() == expected, z.namelist()\n"
                  "    for info in z.infolist():\n"
                  "        assert info.compress_type == zipfile.ZIP_STORED\n"
                  "    png = z.read('0001/0000000000.png')\n"
                  "    assert png.startswith(b'\\x89PNG') and len(png) > 500\n"
                  "    txt = z.read('input.txt').decode('utf-8')\n"
                  "    assert \"file '0001/0000000000.png'\" in txt\n"
                  "    assert \"file '0002/0000000002.png'\" in txt\n"
                  "    assert \"file '0003/0000000004.png'\" in txt\n"
                  "    assert 'duration ' in txt\n"
                  "    sh = z.read('ffmpeg.sh').decode('utf-8')\n"
                  "    assert 'libvpx-vp9' in sh and 'yuva420p' in sh\n"
                  "    assert 'output.webm' in sh\n"
                  "    sh_mode = (z.getinfo('ffmpeg.sh').external_attr >> 16) & "
                  "0o777\n"
                  "    assert sh_mode == 0o755\n"),
              zipPath});
    QVERIFY(py.waitForFinished(5000));
    QCOMPARE(py.exitStatus(), QProcess::NormalExit);
    QCOMPARE(py.exitCode(), 0);
  }

  void exportRangeExportsOnlySelectedSlice() {
    const QString csvPath = tempHome.filePath("range_export.csv");
    QFile f(csvPath);
    QVERIFY(f.open(QFile::WriteOnly | QFile::Text));
    f.write("timestamp,speed,brake,steer,throttle,rpm,yaw,latg\n"
            "1000,50,0,0,1.5,3000,0,0\n"
            "1200,80,10,5,2.5,4500,5,0.3\n");
    f.close();

    ReplayModel replay;
    replay.loadUrl(QUrl::fromLocalFile(csvPath));
    QCOMPARE(replay.size(), 7);
    QCOMPARE(replay.exportStartIndex(), 0);
    QCOMPARE(replay.exportEndIndex(), 6);
    QCOMPARE(replay.exportRangeFrameCount(), 7);
    QCOMPARE(replay.exportRangeDurationMs(), 200);

    // Selecting start beyond end pushes end forward; end before start pulls
    // start backward.
    replay.setExportStartIndex(5);
    replay.setExportEndIndex(2);
    QCOMPARE(replay.exportStartIndex(), 2);
    QCOMPARE(replay.exportEndIndex(), 2);

    replay.setExportStartIndex(2);
    replay.setExportEndIndex(4);
    QCOMPARE(replay.exportRangeFrameCount(), 3);
    QVERIFY(replay.exportRangeDurationMs() > 0);
    QVERIFY(replay.exportRangeDurationMs() < 200);

    QTemporaryDir zipDir;
    QVERIFY(zipDir.isValid());
    const QString zipPath = zipDir.filePath("slice.zip");

    QSignalSpy finishedSpy(&replay, &ReplayModel::exportFinished);
    QVERIFY(replay.startZipExportToFile(zipPath, 320, 160, true, true));
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
    QCOMPARE(replay.exportCurrentFrame(), 3);
    QCOMPARE(replay.exportTotalFrames(), 3);

    QProcess py;
    py.start(QStringLiteral("python3"),
             {QStringLiteral("-c"),
              QStringLiteral(
                  "import sys, zipfile\n"
                  "with zipfile.ZipFile(sys.argv[1], 'r') as z:\n"
                  "    pngs = [n for n in z.namelist() if n.endswith('.png')]\n"
                  "    assert len(pngs) == 3, pngs\n"),
              zipPath});
    QVERIFY(py.waitForFinished(5000));
    QCOMPARE(py.exitCode(), 0);

    replay.resetExportRange();
    QCOMPARE(replay.exportStartIndex(), 0);
    QCOMPARE(replay.exportEndIndex(), 6);
  }

  void cancelZipExportRemovesPartialFile() {
    const QString csvPath = tempHome.filePath("zip_cancel.csv");
    QFile f(csvPath);
    QVERIFY(f.open(QFile::WriteOnly | QFile::Text));
    f.write("timestamp,speed,brake,steer,throttle,rpm,yaw,latg\n"
            "1000,50,0,0,1.5,3000,0,0\n"
            "25000,120,20,15,3.2,6500,10,0.6\n");
    f.close();

    ReplayModel replay;
    replay.loadUrl(QUrl::fromLocalFile(csvPath));
    QVERIFY(replay.size() > 500);

    QTemporaryDir zipDir;
    QVERIFY(zipDir.isValid());
    const QString zipPath = zipDir.filePath("cancelled.zip");

    QVERIFY(replay.startZipExportToFile(zipPath, 400, 472, true, false));
    replay.cancelExport();
    QVERIFY(!replay.exporting());
    QCOMPARE(replay.exportCurrentFrame(), 0);
    QVERIFY(!QFile::exists(zipPath));
  }

  void cancelFolderExportRemovesPartialDirectory() {
    const QString csvPath = tempHome.filePath("folder_cancel.csv");
    QFile f(csvPath);
    QVERIFY(f.open(QFile::WriteOnly | QFile::Text));
    f.write("timestamp,speed,brake,steer,throttle,rpm,yaw,latg\n"
            "1000,50,0,0,1.5,3000,0,0\n"
            "25000,120,20,15,3.2,6500,10,0.6\n");
    f.close();

    ReplayModel replay;
    replay.setPreferFfmpegPipe(false);
    replay.loadUrl(QUrl::fromLocalFile(csvPath));
    QVERIFY(replay.size() > 500);

    QVERIFY(replay.startExport(400, 472, true, false));
    const QString partialDir = replay.exportDirectory();
    replay.cancelExport();
    QVERIFY(!replay.exporting());
    QCOMPARE(replay.exportCurrentFrame(), 0);
    QVERIFY(!QDir(partialDir).exists());
  }

  void exportsDesktopFolderFallbackWithChunkedDirsColonFreeNameAndWebm() {
    const QString csvPath = tempHome.filePath("folder_export.csv");
    QFile f(csvPath);
    QVERIFY(f.open(QFile::WriteOnly | QFile::Text));
    f.write("timestamp,speed,brake,steer,throttle,rpm,yaw,latg\n"
            "1000,50,0,0,1.5,3000,0,0\n"
            "1067,60,10,5,2.0,3500,2,0.1\n");
    f.close();

    ReplayModel replay;
    replay.setPreferFfmpegPipe(false);
    QSignalSpy finishedSpy(&replay, &ReplayModel::exportFinished);
    replay.loadUrl(QUrl::fromLocalFile(csvPath));
    QCOMPARE(replay.size(), 3);
    replay.setFramesPerDirectory(2);

    QVERIFY(replay.startExport(400, 200, true, true));
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
    QVERIFY(!replay.exporting());
    const QString exportDir = replay.lastExportPath();
    QVERIFY(!QFileInfo(exportDir).fileName().contains(':'));
    QVERIFY(QFile::exists(exportDir + "/0001/0000000000.png"));
    QVERIFY(QFile::exists(exportDir + "/0001/0000000001.png"));
    QVERIFY(QFile::exists(exportDir + "/0002/0000000002.png"));
    QVERIFY(QFile::exists(exportDir + "/input.txt"));
    QVERIFY(QFile::exists(exportDir + "/ffmpeg.sh"));

    QFile scriptFile(exportDir + "/ffmpeg.sh");
    QVERIFY(scriptFile.open(QFile::ReadOnly | QFile::Text));
    const QString script = QString::fromUtf8(scriptFile.readAll());
    QVERIFY(script.contains("libvpx-vp9"));
    QVERIFY(script.contains("yuva420p"));
    QVERIFY(script.contains("output.webm"));
  }

  void exportsDirectWebmViaFfmpegPipeWhenAvailable() {
    ReplayModel replay;
    if (!replay.ffmpegAvailable()) {
      QSKIP("ffmpeg executable not installed in PATH");
    }

    const QString csvPath = tempHome.filePath("direct_webm.csv");
    QFile f(csvPath);
    QVERIFY(f.open(QFile::WriteOnly | QFile::Text));
    f.write("timestamp,speed,brake,steer,throttle,rpm,yaw,latg\n"
            "1000,176,0,-1,1.99,4590,-1,0.03\n"
            "1400,180,15,-12,2.80,5400,-6,0.28\n");
    f.close();

    QSignalSpy errorSpy(&replay, &ReplayModel::error);
    QSignalSpy finishedSpy(&replay, &ReplayModel::exportFinished);
    replay.loadUrl(QUrl::fromLocalFile(csvPath));
    QCOMPARE(errorSpy.count(), 0);
    QVERIFY(replay.size() >= 10);

    QVERIFY(replay.startExport(400, 200, true, true));
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 15000);
    QCOMPARE(errorSpy.count(), 0);
    QVERIFY(!replay.exporting());

    const QString webmPath = replay.lastExportPath();
    QVERIFY(webmPath.endsWith(QStringLiteral(".webm")));
    QVERIFY(QFileInfo(webmPath).size() > 500);

    const QString ffprobe =
        QStandardPaths::findExecutable(QStringLiteral("ffprobe"));
    if (!ffprobe.isEmpty()) {
      QProcess probe;
      probe.start(
          ffprobe,
          {QStringLiteral("-v"), QStringLiteral("error"),
           QStringLiteral("-show_entries"),
           QStringLiteral("stream=codec_name:stream_tags=alpha_mode"),
           QStringLiteral("-of"), QStringLiteral("default=noprint_wrappers=1"),
           webmPath});
      QVERIFY(probe.waitForFinished(5000));
      QCOMPARE(probe.exitCode(), 0);
      const QString out = QString::fromUtf8(probe.readAllStandardOutput());
      QVERIFY(out.contains(QStringLiteral("codec_name=vp9")));
      QVERIFY(out.contains(QStringLiteral("TAG:alpha_mode=1")));
    }
  }

private:
  QTemporaryDir tempHome;
};

QTEST_MAIN(TestDataLoggerAndReplay)
#include "test_datalogger_replay.moc"
