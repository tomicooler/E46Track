#include "location.h"

#include <QDebug>
#include <QGuiApplication>
#if QT_CONFIG(permissions)
#include <QPermissions>
#endif

Location::Location(const std::shared_ptr<Model> &model, QObject *parent)
    : QObject(parent), model(model),
      source(QGeoPositionInfoSource::createDefaultSource(nullptr)) {
  if (!source) {
    qDebug() << "no location service was available";
    return;
  }

  connect(source.get(), &QGeoPositionInfoSource::positionUpdated, this,
          &Location::positionUpdated);
  source->setUpdateInterval(source->minimumUpdateInterval());
  source->setPreferredPositioningMethods(
      QGeoPositionInfoSource::AllPositioningMethods); // satellite as soon as
                                                      // available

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
    model->setBearing(pos.attribute(QGeoPositionInfo::Direction));
  }
  if (m_useGpsSpeed && pos.hasAttribute(QGeoPositionInfo::GroundSpeed)) {
    model->setSpeed(pos.attribute(QGeoPositionInfo::GroundSpeed) * 3.6);
  }
}
