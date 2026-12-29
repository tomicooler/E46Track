#include "replaymodel.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QQmlFile>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>
#include <QTimer>

#include <algorithm>
#include <cmath>

namespace {

constexpr double kReplayTargetFps = 60.0;

double interpolateBearing(double fromDeg, double toDeg, double t) {
  double delta = std::fmod(toDeg - fromDeg, 360.0);
  if (delta > 180.0) {
    delta -= 360.0;
  } else if (delta < -180.0) {
    delta += 360.0;
  }
  double result = std::fmod(fromDeg + delta * t, 360.0);
  if (result < 0.0) {
    result += 360.0;
  }
  return result;
}

} // namespace

ReplayModel::ReplayModel(QObject *parent) : QObject(parent) {
  connect(&m_history, &TelemetryHistory::windowSecondsChanged, this,
          &ReplayModel::chartWindowSecondsChanged);
}

QUrl ReplayModel::directory() {
  QStringList locations =
      QStandardPaths::standardLocations(QStandardPaths::DownloadLocation);
  return locations.isEmpty() ? QUrl{} : QUrl::fromLocalFile(locations.first());
}

QString ReplayModel::exportDirectory() {
  if (!m_exportDir.isEmpty()) {
    QDir dir;
    dir.mkdir(m_exportDir);
  }
  return m_exportDir;
}

void ReplayModel::loadUrl(const QUrl &url) {
  m_index = 0;
  m_size = 0;
  m_playing = false;
  emit indexChanged(m_index);
  emit sizeChanged(m_size);
  m_exportDir.clear();
  m_sequence.clear();
  m_history.clear();

  const QString filePath = url.scheme() == QStringLiteral("content")
                               ? url.toString()
                               : QQmlFile::urlToLocalFileOrQrc(url);
  QFile file(filePath);
  if (!file.open(QFile::ReadOnly)) {
    emit error(tr("Could not open file. '%1'").arg(file.errorString()));
    return;
  }

  m_exportDir = QString("%1/e46track_export_%2")
                    .arg(directory().toLocalFile())
                    .arg(QDateTime::fromMSecsSinceEpoch(
                             QDateTime::currentMSecsSinceEpoch())
                             .toString("yyyy-MM-dd_hh:mm:ss"));

  QTextStream stream(&file);
  stream.setEncoding(QStringConverter::Utf8);

  bool skip_header = true;
  m_hasSpeed = false;
  m_hasBrake = false;
  m_hasYaw = false;
  m_hasLatg = false;
  while (!stream.atEnd()) {
    const QString line = stream.readLine();
    if (skip_header) {
      skip_header = false;
      continue;
    }

    if (line.trimmed().isEmpty()) {
      continue;
    }

    const QStringList fields = line.split(',');

    if (fields.size() != 8 &&
        fields.size() != 12) { // ugly but good enough for me :)
      emit error(tr("Invalid row count '%1'").arg(fields.join(",")));
      return;
    }

    Model::Data data;
    data.timestamp = fields.at(0).toULongLong();
    if (fields.size() == 12) {
      data.latitude = fields.at(1).toDouble();
      data.longitude = fields.at(2).toDouble();
      data.altitude = fields.at(3).toDouble();
      data.bearing = fields.at(4).toDouble();
    }
    int speedShift = fields.size() == 8 ? 0 : 4;
    data.speed = fields.at(1 + speedShift).toDouble();
    data.brake = fields.at(2 + speedShift).toDouble();
    data.steeringAngle = fields.at(3 + speedShift).toDouble();
    data.throttle = fields.at(4 + speedShift).toDouble();
    data.rpm = fields.at(5 + speedShift).toDouble();
    data.yaw = fields.at(6 + speedShift).toDouble();
    data.latg = fields.at(7 + speedShift).toDouble();

    m_hasSpeed = m_hasSpeed || data.speed > 0.0;
    m_hasBrake = m_hasBrake || std::abs(data.brake) > 1e-6;
    m_hasYaw = m_hasYaw || std::abs(data.yaw) > 1e-6;
    m_hasLatg = m_hasLatg || std::abs(data.latg) > 1e-6;

    if (!m_sequence.isEmpty()) { // interpolate to 60 fps
      const Model::Data start = m_sequence.last();
      const qint64 diff_timestamp = data.timestamp - start.timestamp;
      if (diff_timestamp > 0) {
        const int intervals = std::max(
            1, static_cast<int>(std::llround(
                   static_cast<double>(diff_timestamp) * kReplayTargetFps /
                   1000.0)));

        // Insert (intervals - 1) intermediate frames strictly between start
        // and data; data itself is appended after the loop at t = 1.0.
        // Computing each frame directly from start and data avoids cumulative
        // integer-truncation drift on timestamps and duplicate endpoint frames.
        for (int i = 1; i < intervals; ++i) {
          const double t =
              static_cast<double>(i) / static_cast<double>(intervals);
          Model::Data frame;
          frame.timestamp =
              start.timestamp +
              std::llround(static_cast<double>(diff_timestamp) * t);
          frame.latitude =
              start.latitude + (data.latitude - start.latitude) * t;
          frame.longitude =
              start.longitude + (data.longitude - start.longitude) * t;
          frame.altitude =
              start.altitude + (data.altitude - start.altitude) * t;
          frame.bearing = interpolateBearing(start.bearing, data.bearing, t);
          frame.speed = start.speed + (data.speed - start.speed) * t;
          frame.brake = start.brake + (data.brake - start.brake) * t;
          frame.steeringAngle =
              start.steeringAngle +
              (data.steeringAngle - start.steeringAngle) * t;
          frame.throttle =
              start.throttle + (data.throttle - start.throttle) * t;
          frame.rpm = start.rpm + (data.rpm - start.rpm) * t;
          frame.yaw = start.yaw + (data.yaw - start.yaw) * t;
          frame.latg = start.latg + (data.latg - start.latg) * t;
          m_sequence << frame;
        }
      }
    }
    m_sequence << data;
  }

  if (m_sequence.isEmpty()) {
    emit error(tr("No valid data in file='%1'").arg(file.fileName()));
    return;
  }

  m_size = m_sequence.size();
  emit hasSpeedChanged(m_hasSpeed);
  emit hasBrakeChanged(m_hasBrake);
  emit hasYawChanged(m_hasYaw);
  emit hasLatgChanged(m_hasLatg);
  emit sizeChanged(m_size);
  m_model.setData(m_sequence.at(m_index));
  m_history.setWindowFromSequence(m_sequence, m_index);
  emit modelChanged();
}

void ReplayModel::next() {
  if (m_sequence.isEmpty())
    return;

  setIndex(m_index + 1);
  if (m_playing) {
    if (m_index < m_sequence.size() - 1) {
      const qint64 delayMs = std::max<qint64>(
          0, m_sequence.at(m_index + 1).timestamp - m_model.timestamp());
      QTimer::singleShot(delayMs, this, &ReplayModel::next);
    } else {
      m_playing = false;
    }
  }

  emit indexChanged(m_index);
}

void ReplayModel::prev() {
  if (m_sequence.isEmpty())
    return;

  setIndex(m_index - 1);

  emit indexChanged(m_index);
}

void ReplayModel::playPause() {
  m_playing = !m_playing;
  if (m_playing) {
    next();
  }
}

void ReplayModel::writeFFmpegHelper() {
  QFile helper{QString{"%1/ffmpeg.sh"}.arg(m_exportDir)};
  if (helper.open(QFile::WriteOnly)) {
    helper.write("#!/bin/bash\n");
    helper.write("ffmpeg -f concat -i input.txt output.mp4\n");
    helper.setPermissions(helper.permissions() | QFile::Permission::ExeUser);
  }
  m_FFmpegConcat.reset();
}

void ReplayModel::currentFrameExported(const QString &frameFilename) {
  if (!m_FFmpegConcat) {
    m_FFmpegConcat.emplace(QString{"%1/input.txt"}.arg(m_exportDir));
    if (!m_FFmpegConcat.value().open(QFile::WriteOnly)) {
      m_FFmpegConcat.reset();
      return;
    }
  } else if (index() > 0 && index() < m_sequence.size()) {
    m_FFmpegConcat.value().write(
        QString{"duration %1\n"}
            .arg(QString::number(
                static_cast<double>(m_sequence.at(index()).timestamp -
                                    m_sequence.at(index() - 1).timestamp) /
                    1000.0,
                'f', 3))
            .toUtf8());
  }
  m_FFmpegConcat.value().write(
      QString{"file '%1'\n"}.arg(frameFilename).toUtf8());
  m_FFmpegConcat->flush();
}

Model *ReplayModel::model() { return &m_model; }

TelemetryHistory *ReplayModel::history() { return &m_history; }

int ReplayModel::chartWindowSeconds() const {
  return m_history.windowSeconds();
}

int ReplayModel::index() const { return m_index; }

int ReplayModel::size() const { return m_size; }

bool ReplayModel::hasSpeed() const { return m_hasSpeed; }

bool ReplayModel::hasBrake() const { return m_hasBrake; }

bool ReplayModel::hasYaw() const { return m_hasYaw; }

bool ReplayModel::hasLatg() const { return m_hasLatg; }

void ReplayModel::setIndex(int index) {
  if (index > size() - 1)
    index = size() - 1;

  if (index < 0)
    index = 0;

  if (m_index == index)
    return;

  m_index = index;

  m_model.setData(m_sequence.at(m_index));
  m_history.setWindowFromSequence(m_sequence, m_index);

  emit indexChanged(m_index);
  emit modelChanged();
}

void ReplayModel::setChartWindowSeconds(int seconds) {
  m_history.setWindowSeconds(seconds);
  if (!m_sequence.isEmpty()) {
    m_history.setWindowFromSequence(m_sequence, m_index);
  }
}
