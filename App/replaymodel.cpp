#include "replaymodel.h"

#include "androidstorage.h"

#include <QBuffer>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQmlFile>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>
#include <QTimer>

#include <algorithm>
#include <cmath>

namespace {

constexpr double kReplayTargetFps = 60.0;
constexpr char kExportTimestampFormat[] = "yyyy-MM-dd_hh-mm-ss";
constexpr char kFfmpegScript[] =
    "#!/bin/bash\n"
    "set -euo pipefail\n"
    "ffmpeg -f concat -i input.txt -c:v libvpx-vp9 -pix_fmt yuva420p "
    "-b:v 0 -crf 24 -auto-alt-ref 0 output.webm\n";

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

ReplayModel::~ReplayModel() { cancelExport(); }

QUrl ReplayModel::directory() {
  QStringList locations =
      QStandardPaths::standardLocations(QStandardPaths::DownloadLocation);
  return locations.isEmpty() ? QUrl{} : QUrl::fromLocalFile(locations.first());
}

QString ReplayModel::exportDirectory() {
  if (!m_exportDir.isEmpty()) {
    QDir dir;
    dir.mkpath(m_exportDir);
  }
  return m_exportDir;
}

void ReplayModel::loadUrl(const QUrl &url) {
  cancelExport();

  m_index = 0;
  m_size = 0;
  m_exportStartIndex = 0;
  m_exportEndIndex = 0;
  m_playing = false;
  emit indexChanged(m_index);
  emit sizeChanged(m_size);
  emit exportRangeChanged();
  m_exportDir.clear();
  m_sequence.clear();
  m_history.clear();
  if (!m_lastExportPath.isEmpty() || !m_lastExportUri.isEmpty()) {
    m_lastExportPath.clear();
    m_lastExportUri.clear();
    emit lastExportChanged();
  }

  QFile file;
  if (url.scheme() == QStringLiteral("content")) {
    // Preserve percent-encoding (e.g. msf%3A123) for Android ContentResolver;
    // fall back to PrettyDecoded if a platform build expects the decoded form.
    file.setFileName(url.toString(QUrl::FullyEncoded));
    if (!file.open(QFile::ReadOnly)) {
      file.setFileName(url.toString());
      if (!file.open(QFile::ReadOnly)) {
        emit error(tr("Could not open file. '%1'").arg(file.errorString()));
        return;
      }
    }
  } else {
    file.setFileName(QQmlFile::urlToLocalFileOrQrc(url));
    if (!file.open(QFile::ReadOnly)) {
      emit error(tr("Could not open file. '%1'").arg(file.errorString()));
      return;
    }
  }

  m_exportDir = QStringLiteral("%1/e46track_export_%2")
                    .arg(directory().toLocalFile())
                    .arg(QDateTime::currentDateTime().toString(
                        QLatin1String(kExportTimestampFormat)));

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
  m_exportStartIndex = 0;
  m_exportEndIndex = m_size - 1;
  emit hasSpeedChanged(m_hasSpeed);
  emit hasBrakeChanged(m_hasBrake);
  emit hasYawChanged(m_hasYaw);
  emit hasLatgChanged(m_hasLatg);
  emit sizeChanged(m_size);
  emit exportRangeChanged();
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
  if (m_exporting)
    return;

  m_playing = !m_playing;
  if (m_playing) {
    next();
  }
}

void ReplayModel::writeFFmpegHelper() {
  QFile helper{QStringLiteral("%1/ffmpeg.sh").arg(m_exportDir)};
  if (helper.open(QFile::WriteOnly)) {
    helper.write(kFfmpegScript);
    helper.setPermissions(helper.permissions() | QFile::Permission::ExeUser);
  }
  m_FFmpegConcat.reset();
}

void ReplayModel::currentFrameExported(const QString &frameFilename) {
  if (!m_FFmpegConcat) {
    m_FFmpegConcat.emplace(QStringLiteral("%1/input.txt").arg(m_exportDir));
    if (!m_FFmpegConcat.value().open(QFile::WriteOnly)) {
      m_FFmpegConcat.reset();
      return;
    }
  } else if (index() > 0 && index() < m_sequence.size()) {
    m_FFmpegConcat.value().write(
        QStringLiteral("duration %1\n")
            .arg(QString::number(
                static_cast<double>(m_sequence.at(index()).timestamp -
                                    m_sequence.at(index() - 1).timestamp) /
                    1000.0,
                'f', 3))
            .toUtf8());
  }
  m_FFmpegConcat.value().write(
      QStringLiteral("file '%1'\n").arg(frameFilename).toUtf8());
  m_FFmpegConcat->flush();
}

void ReplayModel::resetExportRange() {
  if (m_sequence.isEmpty()) {
    return;
  }
  const int newStart = 0;
  const int newEnd = m_size - 1;
  if (m_exportStartIndex == newStart && m_exportEndIndex == newEnd) {
    return;
  }
  m_exportStartIndex = newStart;
  m_exportEndIndex = newEnd;
  emit exportRangeChanged();
}

qint64 ReplayModel::timestampAt(int index) const {
  if (index < 0 || index >= m_sequence.size()) {
    return 0;
  }
  return m_sequence.at(index).timestamp;
}

void ReplayModel::setFramesPerDirectory(int framesPerDirectory) {
  m_framesPerDirectory = std::max(1, framesPerDirectory);
}

int ReplayModel::framesPerDirectory() const { return m_framesPerDirectory; }

QString ReplayModel::frameRelativePath(int frameNumber) const {
  const int dirNumber = (frameNumber / m_framesPerDirectory) + 1;
  return QStringLiteral("%1/%2.png")
      .arg(dirNumber, 4, 10, QLatin1Char('0'))
      .arg(frameNumber, 10, 10, QLatin1Char('0'));
}

bool ReplayModel::startExport(int fromIndex, int toIndex) {
  if (m_exporting || m_sequence.isEmpty()) {
    return false;
  }

  m_playing = false;
  const int startIndex = std::clamp(
      fromIndex >= 0 ? fromIndex : m_exportStartIndex, 0, m_size - 1);
  const int endIndex = std::clamp(toIndex >= 0 ? toIndex : m_exportEndIndex,
                                  startIndex, m_size - 1);
  const QString timestamp = QDateTime::currentDateTime().toString(
      QLatin1String(kExportTimestampFormat));

#ifdef Q_OS_ANDROID
  const QString fileName =
      QStringLiteral("e46track_export_%1.zip").arg(timestamp);
  const AndroidStorage::OpenDownloadResult created =
      AndroidStorage::createDownloadFile(
          fileName, QStringLiteral("application/zip"), /*pending=*/true);

  auto file = std::make_unique<QFile>();
  bool opened = false;
  if (created.fd >= 0) {
    opened = file->open(created.fd, QFile::WriteOnly,
                        QFileDevice::AutoCloseHandle);
    if (!opened) {
      AndroidStorage::deleteDownload(created.uri);
    }
  } else if (!created.fallbackPath.isEmpty()) {
    file->setFileName(created.fallbackPath);
    opened = file->open(QFile::WriteOnly);
  }

  if (!opened) {
    const QString reason =
        !created.error.isEmpty() ? created.error : file->errorString();
    emit error(tr("Could not start export: %1").arg(reason));
    return false;
  }

  m_exportMode = ExportMode::Zip;
  m_zipFile = std::move(file);
  m_zipWriter = std::make_unique<ZipWriter>(m_zipFile.get());
  m_activeExportUri = created.uri;
  m_activeExportLocalZipPath = created.fallbackPath;
  m_activeExportDisplayPath = created.displayName;
  beginExportLoop(startIndex, endIndex);
  return true;
#else
  m_exportDir = QStringLiteral("%1/e46track_export_%2")
                    .arg(directory().toLocalFile())
                    .arg(timestamp);
  QDir dir;
  if (!dir.mkpath(m_exportDir)) {
    emit error(tr("Could not create export directory '%1'").arg(m_exportDir));
    return false;
  }
  m_FFmpegConcat.emplace(QStringLiteral("%1/input.txt").arg(m_exportDir));
  if (!m_FFmpegConcat.value().open(QFile::WriteOnly)) {
    const QString reason = m_FFmpegConcat.value().errorString();
    m_FFmpegConcat.reset();
    emit error(tr("Could not create input.txt: %1").arg(reason));
    return false;
  }

  m_exportMode = ExportMode::Folder;
  m_activeExportUri.clear();
  m_activeExportLocalZipPath.clear();
  m_activeExportDisplayPath = m_exportDir;
  beginExportLoop(startIndex, endIndex);
  return true;
#endif
}

bool ReplayModel::startZipExportToFile(const QString &zipPath, int fromIndex,
                                       int toIndex) {
  if (m_exporting || m_sequence.isEmpty() || zipPath.isEmpty()) {
    return false;
  }

  m_playing = false;
  const int startIndex = std::clamp(
      fromIndex >= 0 ? fromIndex : m_exportStartIndex, 0, m_size - 1);
  const int endIndex = std::clamp(toIndex >= 0 ? toIndex : m_exportEndIndex,
                                  startIndex, m_size - 1);

  const QFileInfo info(zipPath);
  if (!info.dir().exists()) {
    QDir().mkpath(info.absolutePath());
  }

  auto file = std::make_unique<QFile>(zipPath);
  if (!file->open(QFile::WriteOnly)) {
    emit error(tr("Could not create ZIP file '%1': %2")
                   .arg(zipPath, file->errorString()));
    return false;
  }

  m_exportMode = ExportMode::Zip;
  m_zipFile = std::move(file);
  m_zipWriter = std::make_unique<ZipWriter>(m_zipFile.get());
  m_activeExportUri.clear();
  m_activeExportLocalZipPath = zipPath;
  m_activeExportDisplayPath = zipPath;
  beginExportLoop(startIndex, endIndex);
  return true;
}

void ReplayModel::beginExportLoop(int startIndex, int endIndex) {
  m_exporting = true;
  m_activeExportStartIndex = startIndex;
  m_activeExportEndIndex = endIndex;
  m_exportTotalFrames = endIndex - startIndex + 1;
  m_exportCurrentFrame = 0;
  m_concatBuffer.clear();

  m_index = startIndex;
  m_model.setData(m_sequence.at(m_index));
  m_history.setWindowFromSequence(m_sequence, m_index);
  emit indexChanged(m_index);
  emit modelChanged();
  emit exportingChanged(true);
  emit exportProgressChanged();

  QTimer::singleShot(0, this, [this]() {
    if (m_exporting) {
      emit exportFrameRequested();
    }
  });
}

QByteArray ReplayModel::buildConcatEntry(const QString &frameFilename,
                                         bool isFirstFrame) {
  QByteArray entry;
  if (!isFirstFrame && m_index > 0 && m_index < m_sequence.size()) {
    entry.append(
        QStringLiteral("duration %1\n")
            .arg(QString::number(
                static_cast<double>(m_sequence.at(m_index).timestamp -
                                    m_sequence.at(m_index - 1).timestamp) /
                    1000.0,
                'f', 3))
            .toUtf8());
  }
  entry.append(QStringLiteral("file '%1'\n").arg(frameFilename).toUtf8());
  return entry;
}

bool ReplayModel::exportFrame(const QImage &image) {
  if (!m_exporting) {
    return false;
  }
  if (image.isNull()) {
    emit error(tr("Failed to capture frame %1").arg(m_exportCurrentFrame));
    cancelExport();
    return false;
  }

  const QString relativePath = frameRelativePath(m_exportCurrentFrame);
  const QByteArray concatEntry =
      buildConcatEntry(relativePath, m_exportCurrentFrame == 0);

  if (m_exportMode == ExportMode::Zip) {
    QByteArray pngBytes;
    QBuffer buffer(&pngBytes);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")) {
      emit error(tr("Failed to encode PNG frame %1").arg(relativePath));
      cancelExport();
      return false;
    }
    if (!m_zipWriter ||
        !m_zipWriter->addFile(relativePath, pngBytes,
                              ZipWriter::kDefaultFileMode)) {
      emit error(tr("Failed to write %1 to ZIP: %2")
                     .arg(relativePath,
                          m_zipWriter ? m_zipWriter->errorString()
                                      : QStringLiteral("writer unavailable")));
      cancelExport();
      return false;
    }
    m_concatBuffer.append(concatEntry);
  } else if (m_exportMode == ExportMode::Folder) {
    const QString fullPath = m_exportDir + QLatin1Char('/') + relativePath;
    const QFileInfo frameInfo(fullPath);
    if (!frameInfo.dir().exists() && !QDir().mkpath(frameInfo.absolutePath())) {
      emit error(
          tr("Failed to create frame directory '%1'").arg(frameInfo.path()));
      cancelExport();
      return false;
    }
    if (!image.save(fullPath, "PNG")) {
      emit error(tr("Failed to save frame '%1'").arg(fullPath));
      cancelExport();
      return false;
    }
    if (m_FFmpegConcat && m_FFmpegConcat->isOpen()) {
      m_FFmpegConcat->write(concatEntry);
      m_FFmpegConcat->flush();
    }
  }

  ++m_exportCurrentFrame;
  emit exportProgressChanged();

  if (m_index < m_activeExportEndIndex) {
    setIndex(m_index + 1);
    QTimer::singleShot(0, this, [this]() {
      if (m_exporting) {
        emit exportFrameRequested();
      }
    });
    return true;
  }

  return finishExport();
}

bool ReplayModel::finishExport() {
  if (!m_exporting) {
    return false;
  }

  if (m_exportMode == ExportMode::Zip) {
    const QByteArray scriptBytes(kFfmpegScript);
    if (!m_zipWriter ||
        !m_zipWriter->addFile(QStringLiteral("input.txt"), m_concatBuffer,
                              ZipWriter::kDefaultFileMode) ||
        !m_zipWriter->addFile(QStringLiteral("ffmpeg.sh"), scriptBytes,
                              ZipWriter::kExecutableFileMode) ||
        !m_zipWriter->finish()) {
      const QString reason = m_zipWriter ? m_zipWriter->errorString()
                                         : QStringLiteral("writer unavailable");
      emit error(tr("Failed to finalize ZIP archive: %1").arg(reason));
      cancelExport();
      return false;
    }
    m_zipWriter.reset();
    if (m_zipFile) {
      m_zipFile->flush();
      m_zipFile->close();
      m_zipFile.reset();
    }
    if (!m_activeExportUri.isEmpty()) {
      AndroidStorage::finalizeDownload(m_activeExportUri);
    }
  } else if (m_exportMode == ExportMode::Folder) {
    writeFFmpegHelper();
  }

  m_lastExportPath = m_activeExportDisplayPath;
  m_lastExportUri = m_activeExportUri;

  m_activeExportUri.clear();
  m_activeExportLocalZipPath.clear();
  m_activeExportDisplayPath.clear();
  m_concatBuffer.clear();
  m_exportMode = ExportMode::None;
  m_exporting = false;

  emit exportingChanged(false);
  emit lastExportChanged();
  emit exportFinished(m_lastExportPath, canShareExport());
  return true;
}

void ReplayModel::cancelExport() {
  if (!m_exporting) {
    return;
  }

  m_zipWriter.reset();
  if (m_zipFile) {
    m_zipFile->close();
    m_zipFile.reset();
  }
  m_FFmpegConcat.reset();
  m_concatBuffer.clear();

  if (!m_activeExportUri.isEmpty()) {
    AndroidStorage::deleteDownload(m_activeExportUri);
  } else if (!m_activeExportLocalZipPath.isEmpty()) {
    QFile::remove(m_activeExportLocalZipPath);
  } else if (m_exportMode == ExportMode::Folder &&
             !m_activeExportDisplayPath.isEmpty()) {
    QDir(m_activeExportDisplayPath).removeRecursively();
  }

  m_activeExportUri.clear();
  m_activeExportLocalZipPath.clear();
  m_activeExportDisplayPath.clear();
  m_exportMode = ExportMode::None;
  m_exporting = false;
  m_exportCurrentFrame = 0;
  m_exportTotalFrames = 0;

  emit exportingChanged(false);
  emit exportProgressChanged();
}

bool ReplayModel::shareLastExport() {
  if (m_lastExportUri.isEmpty()) {
    return false;
  }
  return AndroidStorage::shareContentUri(
      m_lastExportUri, QStringLiteral("application/zip"),
      tr("Share exported telemetry"));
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

int ReplayModel::exportStartIndex() const { return m_exportStartIndex; }

int ReplayModel::exportEndIndex() const { return m_exportEndIndex; }

int ReplayModel::exportRangeFrameCount() const {
  if (m_sequence.isEmpty()) {
    return 0;
  }
  return std::max(0, m_exportEndIndex - m_exportStartIndex + 1);
}

qint64 ReplayModel::exportRangeDurationMs() const {
  if (m_sequence.isEmpty() || m_exportStartIndex < 0 ||
      m_exportEndIndex >= m_sequence.size() ||
      m_exportEndIndex < m_exportStartIndex) {
    return 0;
  }
  return std::max<qint64>(0, m_sequence.at(m_exportEndIndex).timestamp -
                                 m_sequence.at(m_exportStartIndex).timestamp);
}

bool ReplayModel::exporting() const { return m_exporting; }

int ReplayModel::exportCurrentFrame() const { return m_exportCurrentFrame; }

int ReplayModel::exportTotalFrames() const { return m_exportTotalFrames; }

double ReplayModel::exportProgress() const {
  if (m_exportTotalFrames <= 0) {
    return 0.0;
  }
  return std::clamp(static_cast<double>(m_exportCurrentFrame) /
                        static_cast<double>(m_exportTotalFrames),
                    0.0, 1.0);
}

QString ReplayModel::lastExportPath() const { return m_lastExportPath; }

bool ReplayModel::canShareExport() const { return !m_lastExportUri.isEmpty(); }

bool ReplayModel::bundleExportAsZip() const {
#ifdef Q_OS_ANDROID
  return true;
#else
  return false;
#endif
}

void ReplayModel::setIndex(int index) {
  if (m_sequence.isEmpty())
    return;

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

void ReplayModel::setExportStartIndex(int index) {
  if (m_sequence.isEmpty()) {
    return;
  }
  const int clamped = std::clamp(index, 0, m_size - 1);
  const int newEnd = std::max(m_exportEndIndex, clamped);
  if (clamped == m_exportStartIndex && newEnd == m_exportEndIndex) {
    return;
  }
  m_exportStartIndex = clamped;
  m_exportEndIndex = newEnd;
  emit exportRangeChanged();
}

void ReplayModel::setExportEndIndex(int index) {
  if (m_sequence.isEmpty()) {
    return;
  }
  const int clamped = std::clamp(index, 0, m_size - 1);
  const int newStart = std::min(m_exportStartIndex, clamped);
  if (newStart == m_exportStartIndex && clamped == m_exportEndIndex) {
    return;
  }
  m_exportStartIndex = newStart;
  m_exportEndIndex = clamped;
  emit exportRangeChanged();
}
