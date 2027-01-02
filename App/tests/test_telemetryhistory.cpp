#include <QImage>
#include <QPainter>
#include <QtTest>

#include "arcpedalitem.h"
#include "dashboarditem.h"
#include "telemetrychartitem.h"
#include "telemetryhistory.h"

class TestTelemetryHistory : public QObject {
  Q_OBJECT

private slots:
  void convertsThrottleVoltageToPercent() {
    QVERIFY(qAbs(TelemetryHistory::throttleVoltsToPercent(0.75) - 0.0) < 1e-6);
    QVERIFY(qAbs(TelemetryHistory::throttleVoltsToPercent(3.94) - 100.0) < 1e-6);
    QVERIFY(qAbs(TelemetryHistory::throttleVoltsToPercent(2.345) - 50.0) < 1e-6);
    // Clamping outside [0.75, 3.94]
    QVERIFY(qAbs(TelemetryHistory::throttleVoltsToPercent(0.1) - 0.0) < 1e-6);
    QVERIFY(qAbs(TelemetryHistory::throttleVoltsToPercent(4.5) - 100.0) < 1e-6);
  }

  void prunesOldSamplesKeepingOneLeftAnchor() {
    TelemetryHistory history;
    history.setWindowSeconds(5);
    QCOMPARE(history.windowSeconds(), 5);
    QCOMPARE(history.windowMs(), 5000);

    // Append 1 Hz samples from t = 0..10 s
    for (int s = 0; s <= 10; ++s) {
      history.append(s * 1000, s * 10.0, 2.345, s * 5.0);
    }

    // Window is [5000, 10000]; sample at 5000 is the anchor at cutoffTs
    QCOMPARE(history.samples().first().timestampMs, 5000);
    QCOMPARE(history.samples().last().timestampMs, 10000);
    QCOMPARE(history.samples().size(), 6);

    // Non-monotonic timestamp resets the buffer cleanly
    history.append(1000, 42.0, 3.94, 0.0);
    QCOMPARE(history.samples().size(), 1);
    QCOMPARE(history.samples().first().timestampMs, 1000);
    QVERIFY(qAbs(history.samples().first().throttlePct - 100.0) < 1e-6);
  }

  void slicesReplaySequenceAccuratelyOnForwardAndBackwardSeek() {
    QList<Model::Data> seq;
    for (int i = 0; i <= 20; ++i) {
      Model::Data d;
      d.timestamp = 10000 + i * 1000; // 10s .. 30s
      d.speed = 60.0 + i * 5.0;
      d.throttle = 0.75 + (i / 20.0) * (3.94 - 0.75);
      d.brake = i > 10 ? 50.0 : 0.0;
      seq.append(d);
    }

    TelemetryHistory history;
    history.setWindowSeconds(5);

    // Seek near end (t = 28s) -> window [23s, 28s]
    history.setWindowFromSequence(seq, 18);
    QCOMPARE(history.samples().first().timestampMs, 23000);
    QCOMPARE(history.samples().last().timestampMs, 28000);
    QCOMPARE(history.samples().size(), 6);

    // Seek backward to t = 12s -> [10s, 12s]
    history.setWindowFromSequence(seq, 2);
    QCOMPARE(history.samples().first().timestampMs, 10000);
    QCOMPARE(history.samples().last().timestampMs, 12000);
    QCOMPARE(history.samples().size(), 3);
  }

  void paintsBmwMChartCleanlyInOffscreenImage() {
    TelemetryHistory history;
    history.setWindowSeconds(10);
    for (int i = 0; i <= 50; ++i) {
      history.append(1000 + i * 200, 80.0 + i * 2.0,
                     0.75 + (i % 10) / 10.0 * (3.94 - 0.75),
                     i > 35 ? 65.0 : 0.0);
    }

    TelemetryChartItem chart;
    chart.setWidth(400);
    chart.setHeight(240);
    chart.setHistory(&history);

    // Verify high-contrast BMW M tricolor defaults on dark translucent backdrop
    QCOMPARE(chart.speedColor(), QColor("#29B6F6"));
    QCOMPARE(chart.throttleColor(), QColor("#4C8DFF"));
    QCOMPARE(chart.brakeColor(), QColor("#FF3B47"));

    QImage img(400, 140, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    chart.setHeight(140);
    QPainter painter(&img);
    chart.paint(&painter);
    painter.end();

    // Verify rendered chart contains colored trace pixels
    bool hasOpaquePixel = false;
    for (int y = 0; y < img.height() && !hasOpaquePixel; ++y) {
      for (int x = 0; x < img.width(); ++x) {
        if (img.pixelColor(x, y).alpha() > 0) {
          hasOpaquePixel = true;
          break;
        }
      }
    }
    QVERIFY(hasOpaquePixel);

    // Also render half-circle ArcPedalItem for Brake (left) and Throttle (right)
    ArcPedalItem pedal;
    pedal.setWidth(200);
    pedal.setHeight(200);
    pedal.setStartAngle(250.0);
    pedal.setSpanAngle(-140.0);
    pedal.setPosition(0.75);

    QImage pedalImg(200, 200, QImage::Format_ARGB32_Premultiplied);
    pedalImg.fill(Qt::transparent);
    QPainter pp(&pedalImg);
    pedal.paint(&pp);
    pp.end();

    bool pedalHasOpaquePixel = false;
    for (int y = 0; y < pedalImg.height() && !pedalHasOpaquePixel; ++y) {
      for (int x = 0; x < pedalImg.width(); ++x) {
        if (pedalImg.pixelColor(x, y).alpha() > 0) {
          pedalHasOpaquePixel = true;
          break;
        }
      }
    }
    QVERIFY(pedalHasOpaquePixel);
  }

  void paintsUnifiedDashboardItemLiveAndNoChartElapsedPill() {
    Model model;
    model.setSpeed(176.0);
    model.setThrottle(2.0);
    model.setBrake(15.0);
    model.setRpm(4590.0);
    model.setSteeringAngle(-12.0);
    model.setYaw(-5.0);
    model.setLatg(0.35);

    TelemetryHistory history;
    history.setWindowSeconds(10);
    history.append(1000, 170.0, 2.0, 10.0);
    history.append(2000, 176.0, 2.1, 15.0);

    DashboardItem dash;
    dash.setWidth(640);
    dash.setHeight(320);
    dash.setModel(&model);
    dash.setHistory(&history);
    dash.setHorizontalLayout(true);
    dash.setChartVisible(true);

    QImage img(640, 320, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    dash.paint(&p);
    p.end();

    int opaquePixels = 0;
    for (int y = 0; y < img.height(); ++y) {
      for (int x = 0; x < img.width(); ++x) {
        if (img.pixelColor(x, y).alpha() > 0) {
          ++opaquePixels;
        }
      }
    }
    QVERIFY(opaquePixels > 5000);

    // Verify no-chart elapsed pill path renders cleanly too
    dash.setChartVisible(false);
    dash.setKmphDisabled(true);
    dash.setHideSpeedWhenDisabled(false);
    dash.setElapsed(75432);
    img.fill(Qt::transparent);
    QPainter p2(&img);
    dash.paint(&p2);
    p2.end();
    QVERIFY(img.pixelColor(0, 0).alpha() == 0);
  }
};

QTEST_MAIN(TestTelemetryHistory)
#include "test_telemetryhistory.moc"
