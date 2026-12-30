#include "location.h"

#include <cmath>
#include <utility>

#include <QDebug>
#include <QGuiApplication>
#if QT_CONFIG(permissions)
#include <QPermissions>
#endif

Location::Location(const std::shared_ptr<Model> &model, QObject *parent)
    : Location(model,
               std::unique_ptr<QGeoPositionInfoSource>(
                   QGeoPositionInfoSource::createDefaultSource(nullptr)),
               parent) {}

Location::Location(const std::shared_ptr<Model> &model,
                   std::unique_ptr<QGeoPositionInfoSource> positionSource,
                   QObject *parent)
    : QObject(parent), model(model), source(std::move(positionSource)) {
  if (!source) {
    qDebug() << "no location service was available";
    return;
  }

  connect(source.get(), &QGeoPositionInfoSource::positionUpdated, this,
          &Location::positionUpdated);
  // 0 ms requests updates as fast as the provider delivers them (native 1 Hz
  // internal GNSS, or 10-25 Hz when using an external/mock GNSS provider).
  source->setUpdateInterval(0);
  // Prefer satellite fixes so cellular/WiFi network locations do not introduce
  // coarse position jumps when mobile data is enabled (OS A-GPS still works).
  // Qt automatically falls back to supported methods if satellite is absent.
  source->setPreferredPositioningMethods(
      QGeoPositionInfoSource::SatellitePositioningMethods);

#if QT_CONFIG(permissions)
  QLocationPermission locationPermission;
  locationPermission.setAccuracy(QLocationPermission::Precise);
  locationPermission.setAvailability(QLocationPermission::WhenInUse);

  switch (qApp->checkPermission(locationPermission)) {
  case Qt::PermissionStatus::Undetermined:
    qApp->requestPermission(locationPermission, this,
                            [this](const QPermission &permission) {
                              if (permission.status() ==
                                  Qt::PermissionStatus::Granted) {
                                startLocationUpdates();
                              }
                            });
    return;
  case Qt::PermissionStatus::Denied:
    qDebug() << "location permission denied";
    return;
  case Qt::PermissionStatus::Granted:
    break;
  }
#endif

  startLocationUpdates();
}

void Location::startLocationUpdates() {
  if (!source)
    return;

  source->startUpdates();
  if (const auto *const gui =
          qobject_cast<const QGuiApplication *const>(qApp)) {
    connect(gui, &QGuiApplication::applicationStateChanged, this,
            [this](Qt::ApplicationState state) {
              if (!source)
                return;
              switch (state) {
              case Qt::ApplicationState::ApplicationActive:
                source->startUpdates();
                break;
              default:
                source->stopUpdates();
              }
            });
  }
}

bool Location::hasLocation() const {
  return source && source->error() == QGeoPositionInfoSource::NoError;
}

bool Location::useGpsSpeed() const { return m_useGpsSpeed; }

void Location::setUseGpsSpeed(bool enabled) { m_useGpsSpeed = enabled; }

void Location::positionUpdated(const QGeoPositionInfo &pos) {
  if (!model)
    return;

  if (pos.coordinate().isValid()) {
    model->setLatitude(pos.coordinate().latitude());
    model->setLongitude(pos.coordinate().longitude());
    if (pos.coordinate().type() == QGeoCoordinate::Coordinate3D) {
      model->setAltitude(pos.coordinate().altitude());
    }
  }
  if (pos.hasAttribute(QGeoPositionInfo::Direction)) {
    const qreal direction = pos.attribute(QGeoPositionInfo::Direction);
    if (std::isfinite(direction)) {
      model->setBearing(direction);
    }
  }
  if (m_useGpsSpeed && pos.hasAttribute(QGeoPositionInfo::GroundSpeed)) {
    const qreal speedMps = pos.attribute(QGeoPositionInfo::GroundSpeed);
    if (std::isfinite(speedMps) && speedMps >= 0.0) {
      model->setSpeed(speedMps * 3.6);
    }
  }
}
