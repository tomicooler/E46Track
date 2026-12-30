#include <cmath>
#include <limits>
#include <memory>

#include <QGeoCoordinate>
#include <QGeoPositionInfo>
#include <QGeoPositionInfoSource>
#include <QtTest>

#include "location.h"

namespace {

class MockPositionInfoSource : public QGeoPositionInfoSource {
public:
  explicit MockPositionInfoSource(PositioningMethods supported,
                                  QObject *parent = nullptr)
      : QGeoPositionInfoSource(parent), m_supported(supported) {}

  QGeoPositionInfo lastKnownPosition(bool) const override { return {}; }
  PositioningMethods supportedPositioningMethods() const override {
    return m_supported;
  }
  int minimumUpdateInterval() const override { return 100; }
  Error error() const override { return NoError; }

  void startUpdates() override { m_started = true; }
  void stopUpdates() override { m_started = false; }
  void requestUpdate(int) override {}

  void emitPosition(const QGeoPositionInfo &info) {
    emit positionUpdated(info);
  }

  bool started() const { return m_started; }

private:
  PositioningMethods m_supported;
  bool m_started{false};
};

} // namespace

class TestLocation : public QObject {
  Q_OBJECT

private slots:
  void configuresSatelliteMethodsAndUnthrottledInterval() {
    auto model = std::make_shared<Model>();
    auto mock = std::make_unique<MockPositionInfoSource>(
        QGeoPositionInfoSource::AllPositioningMethods);
    auto *rawMock = mock.get();

    Location location(model, std::move(mock));
    QVERIFY(location.hasLocation());
    QCOMPARE(rawMock->updateInterval(), 0);
    QCOMPARE(rawMock->preferredPositioningMethods(),
             QGeoPositionInfoSource::SatellitePositioningMethods);

    QGeoPositionInfo info(QGeoCoordinate(47.50, 19.05, 110.0),
                          QDateTime::currentDateTimeUtc());
    info.setAttribute(QGeoPositionInfo::GroundSpeed, 20.0); // 72.0 km/h
    rawMock->emitPosition(info);
    QVERIFY(qAbs(model->speed() - 72.0) < 1e-6);
  }

  void fallsBackToSupportedMethodsWhenSatelliteUnavailable() {
    auto model = std::make_shared<Model>();
    auto mock = std::make_unique<MockPositionInfoSource>(
        QGeoPositionInfoSource::NonSatellitePositioningMethods);
    auto *rawMock = mock.get();

    Location location(model, std::move(mock));
    QCOMPARE(rawMock->preferredPositioningMethods(),
             QGeoPositionInfoSource::NonSatellitePositioningMethods);
  }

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
    model->setSpeed(132.5); // e.g. from PT-CAN 0x1F0 front wheels or DME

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
    // Vehicle speed from PT-CAN / DME must NOT be overwritten
    QVERIFY(qAbs(model->speed() - 132.5) < 1e-6);
  }

  void ignoresMissingOrInvalidGroundSpeedAndDirectionAttributes() {
    auto model = std::make_shared<Model>();
    model->setSpeed(80.0);
    model->setBearing(90.0);

    Location location(model);
    QGeoPositionInfo missing(QGeoCoordinate(47.5, 19.0),
                             QDateTime::currentDateTimeUtc());
    location.positionUpdated(missing);
    QVERIFY(qAbs(model->speed() - 80.0) < 1e-6);
    QVERIFY(qAbs(model->bearing() - 90.0) < 1e-6);

    QGeoPositionInfo invalid(QGeoCoordinate(47.5, 19.0),
                             QDateTime::currentDateTimeUtc());
    invalid.setAttribute(QGeoPositionInfo::GroundSpeed, -5.0);
    invalid.setAttribute(QGeoPositionInfo::Direction,
                         std::numeric_limits<double>::quiet_NaN());
    location.positionUpdated(invalid);
    QVERIFY(qAbs(model->speed() - 80.0) < 1e-6);
    QVERIFY(qAbs(model->bearing() - 90.0) < 1e-6);

    QGeoPositionInfo nanSpeed(QGeoCoordinate(47.5, 19.0),
                              QDateTime::currentDateTimeUtc());
    nanSpeed.setAttribute(QGeoPositionInfo::GroundSpeed,
                          std::numeric_limits<double>::quiet_NaN());
    location.positionUpdated(nanSpeed);
    QVERIFY(qAbs(model->speed() - 80.0) < 1e-6);
  }
};

QTEST_MAIN(TestLocation)
#include "test_location.moc"
