#ifndef REPLAYMODEL_H
#define REPLAYMODEL_H

#include <QFile>
#include <QObject>
#include <QUrl>
#include <QList>

#include <optional>

#include "model.h"
#include "telemetryhistory.h"

class ReplayModel : public QObject {
  Q_OBJECT

  Q_PROPERTY(Model *model READ model CONSTANT)
  Q_PROPERTY(TelemetryHistory *history READ history CONSTANT)
  Q_PROPERTY(int chartWindowSeconds READ chartWindowSeconds WRITE
                 setChartWindowSeconds NOTIFY chartWindowSecondsChanged)
  Q_PROPERTY(int index READ index WRITE setIndex NOTIFY indexChanged)
  Q_PROPERTY(int size READ size NOTIFY sizeChanged)
  Q_PROPERTY(bool hasSpeed READ hasSpeed NOTIFY hasSpeedChanged)
  Q_PROPERTY(bool hasBrake READ hasBrake NOTIFY hasBrakeChanged)
  Q_PROPERTY(bool hasYaw READ hasYaw NOTIFY hasYawChanged)
  Q_PROPERTY(bool hasLatg READ hasLatg NOTIFY hasLatgChanged)

public:
  explicit ReplayModel(QObject *parent = nullptr);

  Q_INVOKABLE QUrl directory();
  Q_INVOKABLE QString exportDirectory();
  Q_INVOKABLE void loadUrl(const QUrl &url);
  Q_INVOKABLE void next();
  Q_INVOKABLE void prev();
  Q_INVOKABLE void playPause();
  Q_INVOKABLE void writeFFmpegHelper();
  Q_INVOKABLE void currentFrameExported(const QString &frameFilename);

  Model *model();
  TelemetryHistory *history();
  int chartWindowSeconds() const;
  int index() const;
  int size() const;
  bool hasSpeed() const;
  bool hasBrake() const;
  bool hasYaw() const;
  bool hasLatg() const;

public slots:
  void setIndex(int index);
  void setChartWindowSeconds(int seconds);

signals:
  void error(const QString &message);
  void indexChanged(int index);
  void sizeChanged(int size);
  void modelChanged();
  void chartWindowSecondsChanged(int seconds);
  void hasSpeedChanged(bool hasSpeed);
  void hasBrakeChanged(bool hasBrake);
  void hasYawChanged(bool hasYaw);
  void hasLatgChanged(bool hasLatg);

private:
  Model m_model;
  TelemetryHistory m_history;
  QList<Model::Data> m_sequence;
  int m_index{};
  int m_size{};
  bool m_playing{false};
  QString m_exportDir;
  bool m_hasSpeed{false};
  bool m_hasBrake{false};
  bool m_hasYaw{false};
  bool m_hasLatg{false};
  std::optional<QFile> m_FFmpegConcat;
};

#endif // REPLAYMODEL_H
