#include "replaymodel.h"

#include "androidstorage.h"
#include "zipwriter.h"

#include <QBuffer>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageWriter>
#include <QMetaObject>
#include <QQmlFile>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>
#include <QTimer>

#ifndef Q_OS_ANDROID
#include <QProcess>
#endif

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace {

constexpr double kReplayTargetFps = 30.0;
constexpr char kExportTimestampFormat[] = "yyyy-MM-dd_hh-mm-ss";
constexpr char kFfmpegScript[] =
    "#!/bin/bash\n"
    "set -euo pipefail\n"
    "ffmpeg -f concat -i input.txt -c:v libvpx-vp9 -pix_fmt yuva420p "
    "-b:v 0 -crf 24 -auto-alt-ref 0 -deadline good -cpu-used 4 "
    "-row-mt 1 -threads 0 output.webm\n";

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

QString formatFrameRelativePath(int frameNumber, int framesPerDir) {
  const int dirNumber = (frameNumber / std::max(1, framesPerDir)) + 1;
  return QStringLiteral("%1/%2.png")
      .arg(dirNumber, 4, 10, QLatin1Char('0'))
      .arg(frameNumber, 10, 10, QLatin1Char('0'));
}

QByteArray buildConcatLine(const QList<Model::Data> &sequence, int seqIndex,
                           const QString &frameRelativePath,
                           bool isFirstFrame) {
  QByteArray entry;
  if (!isFirstFrame && seqIndex > 0 && seqIndex < sequence.size()) {
    entry.append(
        QStringLiteral("duration %1\n")
            .arg(QString::number(
                static_cast<double>(sequence.at(seqIndex).timestamp -
                                    sequence.at(seqIndex - 1).timestamp) /
                    1000.0,
                'f', 3))
            .toUtf8());
  }
  entry.append(QStringLiteral("file '%1'\n").arg(frameRelativePath).toUtf8());
  return entry;
}

bool encodeFastPng(const QImage &image, QByteArray &outBytes) {
  outBytes.clear();
  QBuffer buffer(&outBytes);
  if (!buffer.open(QIODevice::WriteOnly)) {
    return false;
  }
  QImageWriter writer(&buffer, "png");
  // Fast zlib level 1 compression (~3-5x faster than Qt's default with
  // minimal size difference on vector/transparent HUD frames).
  writer.setCompression(1);
  return writer.write(image);
}

QByteArray extractTightRgba(const QImage &image) {
  const QImage rgba = image.convertToFormat(QImage::Format_RGBA8888);
  const qsizetype rowBytes = static_cast<qsizetype>(rgba.width()) * 4;
  QByteArray bytes;
  bytes.resize(rowBytes * rgba.height());
  for (int y = 0; y < rgba.height(); ++y) {
    std::memcpy(bytes.data() + y * rowBytes, rgba.constScanLine(y),
                static_cast<size_t>(rowBytes));
  }
  return bytes;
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
  QList<Model::Data> rawSamples;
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

    rawSamples << data;
  }

  if (rawSamples.isEmpty()) {
    emit error(tr("No valid data in file='%1'").arg(file.fileName()));
    return;
  }

  // Resample (upsample 5 Hz K-Line or downsample 50 Hz PT-CAN) onto a uniform
  // 30 fps timeline so live replay, concat scripts, and direct ffmpeg -r 30
  // pipes stay locked to real time.
  const qint64 tStart = rawSamples.first().timestamp;
  const qint64 tEnd = rawSamples.last().timestamp;
  const qint64 totalMs = tEnd - tStart;
  if (rawSamples.size() == 1 || totalMs <= 0) {
    m_sequence = rawSamples;
  } else {
    const int intervals = std::max(
        1, static_cast<int>(std::llround(static_cast<double>(totalMs) *
                                         kReplayTargetFps / 1000.0)));
    m_sequence.reserve(intervals + 1);
    int rawIdx = 0;
    for (int i = 0; i <= intervals; ++i) {
      if (i == 0) {
        m_sequence << rawSamples.first();
        continue;
      }
      if (i == intervals) {
        m_sequence << rawSamples.last();
        continue;
      }

      const qint64 targetTs =
          tStart + std::llround(static_cast<double>(totalMs) *
                                static_cast<double>(i) /
                                static_cast<double>(intervals));
      while (rawIdx + 1 < rawSamples.size() - 1 &&
             rawSamples.at(rawIdx + 1).timestamp < targetTs) {
        ++rawIdx;
      }

      const Model::Data &start = rawSamples.at(rawIdx);
      const Model::Data &end = rawSamples.at(rawIdx + 1);
      const qint64 span = end.timestamp - start.timestamp;
      const double t =
          span > 0
              ? std::clamp(static_cast<double>(targetTs - start.timestamp) /
                               static_cast<double>(span),
                           0.0, 1.0)
              : 0.0;

      Model::Data frame;
      frame.timestamp = targetTs;
      frame.latitude = start.latitude + (end.latitude - start.latitude) * t;
      frame.longitude = start.longitude + (end.longitude - start.longitude) * t;
      frame.altitude = start.altitude + (end.altitude - start.altitude) * t;
      frame.bearing = interpolateBearing(start.bearing, end.bearing, t);
      frame.speed = start.speed + (end.speed - start.speed) * t;
      frame.brake = start.brake + (end.brake - start.brake) * t;
      frame.steeringAngle =
          start.steeringAngle + (end.steeringAngle - start.steeringAngle) * t;
      frame.throttle = start.throttle + (end.throttle - start.throttle) * t;
      frame.rpm = start.rpm + (end.rpm - start.rpm) * t;
      frame.yaw = start.yaw + (end.yaw - start.yaw) * t;
      frame.latg = start.latg + (end.latg - start.latg) * t;
      m_sequence << frame;
    }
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

void ReplayModel::setPreferFfmpegPipe(bool prefer) {
  m_preferFfmpegPipe = prefer;
}

bool ReplayModel::preferFfmpegPipe() const { return m_preferFfmpegPipe; }

DashboardRenderer::Config
ReplayModel::buildRenderConfig(int width, int height, bool chartVisible,
                               bool horizontalLayout) const {
  DashboardRenderer::Config cfg;
  // Ensure even dimensions for VP9/YUV420 compatibility
  cfg.width = std::max(64, width) & ~1;
  cfg.height = std::max(64, height) & ~1;
  cfg.chartVisible = chartVisible;
  cfg.horizontalLayout = horizontalLayout;
  cfg.hasSpeed = m_hasSpeed;
  cfg.hasBrake = m_hasBrake;
  cfg.hasYaw = m_hasYaw;
  cfg.hasLatg = m_hasLatg;
  cfg.steeringRatio = m_model.steeringRatio();
  cfg.chartWindowSeconds = m_history.windowSeconds();
  cfg.baseFont = QGuiApplication::font();
  return cfg;
}

void ReplayModel::joinExportThread() {
  if (m_exportThread.joinable()) {
    m_exportThread.join();
  }
}

bool ReplayModel::startExport(int width, int height, bool chartVisible,
                              bool horizontalLayout, int fromIndex,
                              int toIndex) {
  if (m_exporting || m_sequence.isEmpty()) {
    return false;
  }
  joinExportThread();

  m_playing = false;
  const int startIndex = std::clamp(
      fromIndex >= 0 ? fromIndex : m_exportStartIndex, 0, m_size - 1);
  const int endIndex = std::clamp(toIndex >= 0 ? toIndex : m_exportEndIndex,
                                  startIndex, m_size - 1);
  const QString timestamp = QDateTime::currentDateTime().toString(
      QLatin1String(kExportTimestampFormat));

  ExportJob job;
  job.renderConfig =
      buildRenderConfig(width, height, chartVisible, horizontalLayout);
  job.sequence = m_sequence;
  job.startIndex = startIndex;
  job.endIndex = endIndex;
  job.framesPerDirectory = m_framesPerDirectory;

#ifdef Q_OS_ANDROID
  const QString fileName =
      QStringLiteral("e46track_export_%1.zip").arg(timestamp);
  const AndroidStorage::OpenDownloadResult created =
      AndroidStorage::createDownloadFile(
          fileName, QStringLiteral("application/zip"), /*pending=*/true);
  if (created.fd < 0 && created.fallbackPath.isEmpty()) {
    emit error(tr("Could not start export: %1").arg(created.error));
    return false;
  }
  job.target = ExportTarget::Zip;
  job.androidFd = created.fd;
  job.androidUri = created.uri;
  job.outputPath = created.fallbackPath;
  job.displayPath = created.displayName;
#else
  const QString dlDir = directory().toLocalFile();
  QDir().mkpath(dlDir);
  const QString ffmpegPath =
      m_preferFfmpegPipe
          ? QStandardPaths::findExecutable(QStringLiteral("ffmpeg"))
          : QString();

  if (!ffmpegPath.isEmpty()) {
    job.target = ExportTarget::FfmpegWebm;
    job.ffmpegExecutable = ffmpegPath;
    job.outputPath =
        QStringLiteral("%1/e46track_export_%2.webm").arg(dlDir, timestamp);
    job.displayPath = job.outputPath;
  } else {
    m_exportDir =
        QStringLiteral("%1/e46track_export_%2").arg(dlDir, timestamp);
    if (!QDir().mkpath(m_exportDir)) {
      emit error(tr("Could not create export directory '%1'").arg(m_exportDir));
      return false;
    }
    job.target = ExportTarget::Folder;
    job.outputPath = m_exportDir;
    job.displayPath = m_exportDir;
  }
#endif

  launchExportJob(std::move(job));
  return true;
}

bool ReplayModel::startZipExportToFile(const QString &zipPath, int width,
                                       int height, bool chartVisible,
                                       bool horizontalLayout, int fromIndex,
                                       int toIndex) {
  if (m_exporting || m_sequence.isEmpty() || zipPath.isEmpty()) {
    return false;
  }
  joinExportThread();

  m_playing = false;
  const int startIndex = std::clamp(
      fromIndex >= 0 ? fromIndex : m_exportStartIndex, 0, m_size - 1);
  const int endIndex = std::clamp(toIndex >= 0 ? toIndex : m_exportEndIndex,
                                  startIndex, m_size - 1);

  const QFileInfo info(zipPath);
  if (!info.dir().exists()) {
    QDir().mkpath(info.absolutePath());
  }

  ExportJob job;
  job.target = ExportTarget::Zip;
  job.renderConfig =
      buildRenderConfig(width, height, chartVisible, horizontalLayout);
  job.sequence = m_sequence;
  job.startIndex = startIndex;
  job.endIndex = endIndex;
  job.framesPerDirectory = m_framesPerDirectory;
  job.outputPath = zipPath;
  job.displayPath = zipPath;

  launchExportJob(std::move(job));
  return true;
}

void ReplayModel::launchExportJob(ExportJob job) {
  // Pre-warm font cache on GUI thread before spawning worker threads
  DashboardRenderer::warmUpFontCache(job.renderConfig.baseFont);

  m_exportCancel.store(false);
  m_exporting = true;
  m_exportCurrentFrame = 0;
  m_exportTotalFrames = job.endIndex - job.startIndex + 1;
  m_exportStatusText =
      tr("Exporting 0 / %1 (0%)").arg(m_exportTotalFrames);
  emit exportingChanged(true);
  emit exportProgressChanged();

  m_exportThread =
      std::thread(&ReplayModel::runExportWorker, this, std::move(job));
}

void ReplayModel::runExportWorker(ExportJob job) {
  const int totalFrames = job.endIndex - job.startIndex + 1;
  const qint64 windowMs =
      static_cast<qint64>(job.renderConfig.chartWindowSeconds) * 1000;

  std::unique_ptr<QFile> zipFile;
  std::unique_ptr<ZipWriter> zipWriter;
  QByteArray concatBuffer;
  std::unique_ptr<QFile> folderConcatFile;
#ifndef Q_OS_ANDROID
  std::unique_ptr<QProcess> ffmpegProc;
#endif

  auto cleanupPartial = [&]() {
    zipWriter.reset();
    if (zipFile) {
      zipFile->close();
      zipFile.reset();
    }
    if (folderConcatFile) {
      folderConcatFile->close();
      folderConcatFile.reset();
    }
#ifndef Q_OS_ANDROID
    if (ffmpegProc) {
      if (ffmpegProc->state() != QProcess::NotRunning) {
        ffmpegProc->kill();
        ffmpegProc->waitForFinished(2000);
      }
      ffmpegProc.reset();
    }
#endif
    if (job.target == ExportTarget::Zip) {
      if (!job.androidUri.isEmpty()) {
        AndroidStorage::deleteDownload(job.androidUri);
      } else if (!job.outputPath.isEmpty()) {
        QFile::remove(job.outputPath);
      }
    } else if (job.target == ExportTarget::Folder) {
      if (!job.outputPath.isEmpty()) {
        QDir(job.outputPath).removeRecursively();
      }
    } else if (job.target == ExportTarget::FfmpegWebm) {
      if (!job.outputPath.isEmpty()) {
        QFile::remove(job.outputPath);
      }
    }
  };

  auto reportFailure = [&](const QString &msg) {
    cleanupPartial();
    QMetaObject::invokeMethod(
        this,
        [this, msg]() {
          m_exporting = false;
          m_exportCurrentFrame = 0;
          m_exportTotalFrames = 0;
          m_exportStatusText.clear();
          emit exportingChanged(false);
          emit exportProgressChanged();
          emit error(msg);
        },
        Qt::QueuedConnection);
  };

  auto postProgress = [&](int doneFrames, const QString &status) {
    QMetaObject::invokeMethod(
        this,
        [this, doneFrames, status]() {
          if (!m_exporting) {
            return;
          }
          m_exportCurrentFrame = doneFrames;
          m_exportStatusText = status;
          emit exportProgressChanged();
        },
        Qt::QueuedConnection);
  };

  // 1. Open target sink
  if (job.target == ExportTarget::Zip) {
    zipFile = std::make_unique<QFile>();
    bool opened = false;
    if (job.androidFd >= 0) {
      opened = zipFile->open(job.androidFd, QFile::WriteOnly,
                             QFileDevice::AutoCloseHandle);
    } else {
      zipFile->setFileName(job.outputPath);
      opened = zipFile->open(QFile::WriteOnly);
    }
    if (!opened) {
      reportFailure(
          tr("Could not open ZIP file: %1").arg(zipFile->errorString()));
      return;
    }
    zipWriter = std::make_unique<ZipWriter>(zipFile.get());
  } else if (job.target == ExportTarget::Folder) {
    folderConcatFile =
        std::make_unique<QFile>(job.outputPath + QStringLiteral("/input.txt"));
    if (!folderConcatFile->open(QFile::WriteOnly)) {
      reportFailure(tr("Could not create input.txt: %1")
                        .arg(folderConcatFile->errorString()));
      return;
    }
  } else if (job.target == ExportTarget::FfmpegWebm) {
#ifndef Q_OS_ANDROID
    ffmpegProc = std::make_unique<QProcess>();
    ffmpegProc->setProcessChannelMode(QProcess::MergedChannels);
    const QStringList args{
        QStringLiteral("-y"),
        QStringLiteral("-f"),
        QStringLiteral("rawvideo"),
        QStringLiteral("-pix_fmt"),
        QStringLiteral("rgba"),
        QStringLiteral("-s"),
        QStringLiteral("%1x%2")
            .arg(job.renderConfig.width)
            .arg(job.renderConfig.height),
        QStringLiteral("-r"),
        QStringLiteral("30"),
        QStringLiteral("-i"),
        QStringLiteral("-"),
        QStringLiteral("-c:v"),
        QStringLiteral("libvpx-vp9"),
        QStringLiteral("-pix_fmt"),
        QStringLiteral("yuva420p"),
        QStringLiteral("-b:v"),
        QStringLiteral("0"),
        QStringLiteral("-crf"),
        QStringLiteral("24"),
        QStringLiteral("-auto-alt-ref"),
        QStringLiteral("0"),
        QStringLiteral("-deadline"),
        QStringLiteral("good"),
        QStringLiteral("-cpu-used"),
        QStringLiteral("4"),
        QStringLiteral("-row-mt"),
        QStringLiteral("1"),
        QStringLiteral("-threads"),
        QStringLiteral("0"),
        job.outputPath,
    };
    ffmpegProc->start(job.ffmpegExecutable, args);
    if (!ffmpegProc->waitForStarted(5000)) {
      reportFailure(
          tr("Could not start ffmpeg: %1").arg(ffmpegProc->errorString()));
      return;
    }
#endif
  }

  // 2. Render & encode frames in bounded parallel mini-batches
  const int hwThreads = static_cast<int>(std::thread::hardware_concurrency());
  const int workerCount = std::clamp(hwThreads > 0 ? hwThreads : 2, 1, 8);
  const int batchSize = workerCount * 4;
  const bool needRgba = (job.target == ExportTarget::FfmpegWebm);

  int writtenFrames = 0;
  for (int batchStart = 0; batchStart < totalFrames; batchStart += batchSize) {
    if (m_exportCancel.load()) {
      cleanupPartial();
      return;
    }

    const int batchCount = std::min(batchSize, totalFrames - batchStart);
    std::vector<QByteArray> batchPayloads(static_cast<size_t>(batchCount));
    std::atomic<int> nextItem{0};
    std::atomic<bool> batchFailed{false};

    auto workerFn = [&]() {
      while (!m_exportCancel.load() && !batchFailed.load()) {
        const int localIdx = nextItem.fetch_add(1);
        if (localIdx >= batchCount) {
          break;
        }
        const int frameNum = batchStart + localIdx;
        const int seqIdx = job.startIndex + frameNum;
        const QList<TelemetrySample> slice =
            DashboardRenderer::buildHistorySlice(job.sequence, seqIdx,
                                                 windowMs);
        const QImage img = DashboardRenderer::renderFrame(
            job.renderConfig, job.sequence.at(seqIdx), slice);

        if (needRgba) {
          batchPayloads[static_cast<size_t>(localIdx)] = extractTightRgba(img);
        } else {
          if (!encodeFastPng(img,
                             batchPayloads[static_cast<size_t>(localIdx)])) {
            batchFailed.store(true);
            return;
          }
        }
      }
    };

    const int activeWorkers = std::min(workerCount, batchCount);
    if (activeWorkers <= 1) {
      workerFn();
    } else {
      std::vector<std::thread> workers;
      workers.reserve(static_cast<size_t>(activeWorkers));
      for (int t = 0; t < activeWorkers; ++t) {
        workers.emplace_back(workerFn);
      }
      for (std::thread &w : workers) {
        w.join();
      }
    }

    if (m_exportCancel.load()) {
      cleanupPartial();
      return;
    }
    if (batchFailed.load()) {
      reportFailure(tr("Failed to encode exported PNG frame"));
      return;
    }

    // Write the completed mini-batch in strict sequential order
    for (int localIdx = 0; localIdx < batchCount; ++localIdx) {
      if (m_exportCancel.load()) {
        cleanupPartial();
        return;
      }
      const int frameNum = batchStart + localIdx;
      const int seqIdx = job.startIndex + frameNum;
      const QByteArray &payload =
          batchPayloads[static_cast<size_t>(localIdx)];

      if (job.target == ExportTarget::Zip) {
        const QString relPath =
            formatFrameRelativePath(frameNum, job.framesPerDirectory);
        if (!zipWriter->addFile(relPath, payload,
                                ZipWriter::kDefaultFileMode)) {
          reportFailure(tr("Failed to write %1 to ZIP: %2")
                            .arg(relPath, zipWriter->errorString()));
          return;
        }
        concatBuffer.append(
            buildConcatLine(job.sequence, seqIdx, relPath, frameNum == 0));
      } else if (job.target == ExportTarget::Folder) {
        const QString relPath =
            formatFrameRelativePath(frameNum, job.framesPerDirectory);
        const QString fullPath = job.outputPath + QLatin1Char('/') + relPath;
        const QFileInfo fi(fullPath);
        if (!fi.dir().exists() && !QDir().mkpath(fi.absolutePath())) {
          reportFailure(
              tr("Failed to create frame directory '%1'").arg(fi.path()));
          return;
        }
        QFile frameFile(fullPath);
        if (!frameFile.open(QFile::WriteOnly) ||
            frameFile.write(payload) != payload.size()) {
          reportFailure(tr("Failed to save frame '%1'").arg(fullPath));
          return;
        }
        folderConcatFile->write(
            buildConcatLine(job.sequence, seqIdx, relPath, frameNum == 0));
      } else if (job.target == ExportTarget::FfmpegWebm) {
#ifndef Q_OS_ANDROID
        qint64 offset = 0;
        while (offset < payload.size()) {
          if (m_exportCancel.load()) {
            cleanupPartial();
            return;
          }
          const qint64 written = ffmpegProc->write(
              payload.constData() + offset, payload.size() - offset);
          if (written < 0) {
            reportFailure(tr("Failed piping frames to ffmpeg: %1")
                              .arg(ffmpegProc->errorString()));
            return;
          }
          offset += written;
          while (ffmpegProc->bytesToWrite() > payload.size() * 2) {
            if (m_exportCancel.load()) {
              cleanupPartial();
              return;
            }
            if (!ffmpegProc->waitForBytesWritten(100) &&
                ffmpegProc->state() == QProcess::NotRunning) {
              const QString output =
                  QString::fromUtf8(ffmpegProc->readAll()).trimmed();
              reportFailure(
                  tr("ffmpeg terminated unexpectedly: %1").arg(output));
              return;
            }
          }
        }
#endif
      }

      ++writtenFrames;
    }

    const int pct = static_cast<int>(
        std::lround(100.0 * static_cast<double>(writtenFrames) /
                    static_cast<double>(totalFrames)));
    postProgress(writtenFrames, tr("Exporting %1 / %2 (%3%)")
                                    .arg(writtenFrames)
                                    .arg(totalFrames)
                                    .arg(pct));
  }

  // 3. Finalize archive / video
  if (m_exportCancel.load()) {
    cleanupPartial();
    return;
  }

  if (job.target == ExportTarget::Zip) {
    const QByteArray scriptBytes(kFfmpegScript);
    if (!zipWriter->addFile(QStringLiteral("input.txt"), concatBuffer,
                            ZipWriter::kDefaultFileMode) ||
        !zipWriter->addFile(QStringLiteral("ffmpeg.sh"), scriptBytes,
                            ZipWriter::kExecutableFileMode) ||
        !zipWriter->finish()) {
      reportFailure(
          tr("Failed to finalize ZIP archive: %1").arg(zipWriter->errorString()));
      return;
    }
    zipWriter.reset();
    zipFile->flush();
    zipFile->close();
    zipFile.reset();
    if (!job.androidUri.isEmpty()) {
      AndroidStorage::finalizeDownload(job.androidUri);
    }
  } else if (job.target == ExportTarget::Folder) {
    folderConcatFile->flush();
    folderConcatFile->close();
    folderConcatFile.reset();
    QFile helper(job.outputPath + QStringLiteral("/ffmpeg.sh"));
    if (helper.open(QFile::WriteOnly)) {
      helper.write(kFfmpegScript);
      helper.setPermissions(helper.permissions() | QFile::Permission::ExeUser);
    }
  } else if (job.target == ExportTarget::FfmpegWebm) {
#ifndef Q_OS_ANDROID
    postProgress(totalFrames, tr("Finalizing WebM video..."));
    ffmpegProc->closeWriteChannel();
    while (!ffmpegProc->waitForFinished(100)) {
      if (m_exportCancel.load()) {
        cleanupPartial();
        return;
      }
      if (ffmpegProc->state() == QProcess::NotRunning) {
        break;
      }
    }
    if (ffmpegProc->exitStatus() != QProcess::NormalExit ||
        ffmpegProc->exitCode() != 0) {
      const QString output =
          QString::fromUtf8(ffmpegProc->readAll()).trimmed();
      reportFailure(tr("ffmpeg failed (code %1): %2")
                        .arg(ffmpegProc->exitCode())
                        .arg(output.right(300)));
      return;
    }
    ffmpegProc.reset();
#endif
  }

  const QString finalPath = job.displayPath;
  const QString finalUri = job.androidUri;
  QMetaObject::invokeMethod(
      this,
      [this, finalPath, finalUri, totalFrames]() {
        m_lastExportPath = finalPath;
        m_lastExportUri = finalUri;
        m_exportCurrentFrame = totalFrames;
        m_exportStatusText.clear();
        m_exporting = false;
        emit exportingChanged(false);
        emit exportProgressChanged();
        emit lastExportChanged();
        emit exportFinished(m_lastExportPath, canShareExport());
      },
      Qt::QueuedConnection);
}

void ReplayModel::cancelExport() {
  if (!m_exporting && !m_exportThread.joinable()) {
    return;
  }

  m_exportCancel.store(true);
  joinExportThread();

  if (m_exporting) {
    m_exporting = false;
    m_exportCurrentFrame = 0;
    m_exportTotalFrames = 0;
    m_exportStatusText.clear();
    emit exportingChanged(false);
    emit exportProgressChanged();
  }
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

QString ReplayModel::exportStatusText() const { return m_exportStatusText; }

QString ReplayModel::lastExportPath() const { return m_lastExportPath; }

bool ReplayModel::canShareExport() const { return !m_lastExportUri.isEmpty(); }

bool ReplayModel::bundleExportAsZip() const {
#ifdef Q_OS_ANDROID
  return true;
#else
  return false;
#endif
}

bool ReplayModel::ffmpegAvailable() const {
#ifdef Q_OS_ANDROID
  return false;
#else
  return !QStandardPaths::findExecutable(QStringLiteral("ffmpeg")).isEmpty();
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
