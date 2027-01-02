#ifndef LOCATION_H
#define LOCATION_H

#include <QGeoPositionInfoSource>
#include <QObject>

#include <memory>

#include "model.h"

class Location : public QObject {
  Q_OBJECT
public:
  explicit Location(const std::shared_ptr<Model> &model,
                    QObject *parent = nullptr);
  Location(const std::shared_ptr<Model> &model,
           std::unique_ptr<QGeoPositionInfoSource> source,
           QObject *parent = nullptr);

  bool hasLocation() const;
  bool useGpsSpeed() const;
  void setUseGpsSpeed(bool enabled);

public slots:
  void positionUpdated(const QGeoPositionInfo &pos);

private:
  void startLocationUpdates();

  std::shared_ptr<Model> model;
  std::unique_ptr<QGeoPositionInfoSource> source;
  bool m_useGpsSpeed{true};
};

#endif // LOCATION_H
