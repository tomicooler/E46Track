#include <QGeoCoordinate>
#include <QGeoPositionInfo>
#include <QtTest>

#include "location.h"

class TestLocation : public QObject {
  Q_OBJECT

private slots:
  void updatesCoordinatesAndSpeedWhenGpsSpeedEnabled() {
    auto model = std::make_shared<Model>();
    Location location(model);
    QVERIFY(location.useGpsSpeed());

    QGeoPositionInfo info(QGeoCoordinate(47.4979, 19.0402, 125.0),
                          QDateTime::currentDateTimeUtc());
    info.setAttribute(QGeoPositionInfo::Direction, 180.5);
    info.setAttribute(QGeoPositionInfo::GroundSpeed, 25.0); // 90.0 km/h
    location.positionUpdated(info);

    QVERIFY(qAbs(model->latitude() - 47.4979) < 1e-6);
    QVERIFY(qAbs(model->longitude() - 19.0402) < 1e-6);
    QVERIFY(qAbs(model->altitude() - 125.0) < 1e-6);
    QVERIFY(qAbs(model->bearing() - 180.5) < 1e-6);
    QVERIFY(qAbs(model->speed() - 90.0) < 1e-6);
  }

  void preservesCanSpeedWhileLoggingGpsWhenGpsSpeedDisabled() {
    auto model = std::make_shared<Model>();
    model->setSpeed(132.5); // e.g. from PT-CAN 0x1F0 front wheels

    Location location(model);
    location.setUseGpsSpeed(false);
    QVERIFY(!location.useGpsSpeed());

    QGeoPositionInfo info(QGeoCoordinate(47.5820, 19.2486, 210.0),
                          QDateTime::currentDateTimeUtc());
    info.setAttribute(QGeoPositionInfo::Direction, 42.0);
    info.setAttribute(QGeoPositionInfo::GroundSpeed, 10.0); // 36 km/h stale GPS
    location.positionUpdated(info);

    // GPS coordinates and bearing still update for CSV logging
    QVERIFY(qAbs(model->latitude() - 47.5820) < 1e-6);
    QVERIFY(qAbs(model->longitude() - 19.2486) < 1e-6);
    QVERIFY(qAbs(model->altitude() - 210.0) < 1e-6);
    QVERIFY(qAbs(model->bearing() - 42.0) < 1e-6);
    // Vehicle speed from PT-CAN must NOT be overwritten
    QVERIFY(qAbs(model->speed() - 132.5) < 1e-6);
  }

  void ignoresMissingGroundSpeedAndDirectionAttributes() {
    auto model = std::make_shared<Model>();
    model->setSpeed(80.0);
    model->setBearing(90.0);

    Location location(model);
    QGeoPositionInfo info(QGeoCoordinate(47.5, 19.0),
                          QDateTime::currentDateTimeUtc());
    // No GroundSpeed or Direction set
    location.positionUpdated(info);

    QVERIFY(qAbs(model->speed() - 80.0) < 1e-6);
    QVERIFY(qAbs(model->bearing() - 90.0) < 1e-6);
  }
};

QTEST_MAIN(TestLocation)
#include "test_location.moc"
