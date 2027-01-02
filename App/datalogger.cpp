#include "datalogger.h"

#include "androidstorage.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>

class FileLogger {
public:
  FileLogger(const QString &fileName, bool hasLocation) {
#ifdef Q_OS_ANDROID
    const AndroidStorage::OpenDownloadResult created =
        AndroidStorage::createDownloadFile(fileName, QStringLiteral("text/csv"),
                                           /*pending=*/false);
    if (created.fd >= 0) {
      m_opened = file.open(created.fd, QFile::WriteOnly,
                           QFileDevice::AutoCloseHandle);
      m_displayPath = created.displayName;
      if (!m_opened) {
        m_error = file.errorString();
        AndroidStorage::deleteDownload(created.uri);
      }
    } else if (!created.fallbackPath.isEmpty()) {
      file.setFileName(created.fallbackPath);
      m_opened = file.open(QFile::WriteOnly);
      m_displayPath = created.displayName;
      if (!m_opened) {
        m_error = file.errorString();
      }
    } else {
      m_error = created.error.isEmpty()
                    ? QStringLiteral("Could not create CSV in Downloads")
                    : created.error;
    }
#else
    const QStringList locations =
        QStandardPaths::standardLocations(QStandardPaths::DownloadLocation);
    const QString location =
        locations.isEmpty() ? QStringLiteral("/tmp") : locations.first();
    QDir dir;
    dir.mkpath(location);
    const QString path = location + QLatin1Char('/') + fileName;
    file.setFileName(path);
    m_opened = file.open(QFile::WriteOnly);
    m_displayPath = path;
    if (!m_opened) {
      m_error = file.errorString();
    }
#endif

    if (!m_opened) {
      qDebug() << "Failed to open log file" << m_displayPath << m_error;
      return;
    }

    qDebug() << "path" << m_displayPath << "haslocation" << hasLocation;
    stream.setDevice(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << "timestamp (milliseconds since epoch)";
    if (hasLocation) {
      stream << ",latitude,longitude,altitude,bearing";
    }
    stream << ",speed (kmph),brake "
              "(bar),steeringAngle (degree),throttle (V),rpm,yaw "
              "(degree/sec),latg (g)\n";
    stream.flush();
  }

  bool isOpen() const { return m_opened; }
  QString displayPath() const { return m_displayPath; }
  QString errorString() const { return m_error; }

  QFile file;
  QTextStream stream;

private:
  bool m_opened{false};
  QString m_displayPath;
  QString m_error;
};

DataLogger::DataLogger(QObject *parent) : QObject(parent) {
  setStartTime(QDateTime::currentMSecsSinceEpoch());
}

DataLogger::~DataLogger() {}

bool DataLogger::logging() const { return m_logging; }

qint64 DataLogger::startTime() const { return m_startTime; }

qint64 DataLogger::elapsedTime() const { return m_elapsedTime; }

QString DataLogger::currentFilePath() const { return m_currentFilePath; }

void DataLogger::setModel(const std::shared_ptr<Model> &model) {
  this->model = model;
}

void DataLogger::setHasLocation(bool hasLocation) {
  this->m_hasLocation = hasLocation;
}

void DataLogger::setLogging(bool logging) {
  if (m_logging == logging)
    return;

  if (logging) {
    if (!model) {
      emit loggingChanged(m_logging);
      return;
    }
    setStartTime(QDateTime::currentMSecsSinceEpoch());
    setElapsedTime(0);
    const QString fileName =
        QStringLiteral("e46track_%1.csv")
            .arg(QDateTime::fromMSecsSinceEpoch(m_startTime)
                     .toString(QStringLiteral("yyyy-MM-dd_hh-mm-ss")));
    auto candidate = std::make_unique<FileLogger>(fileName, m_hasLocation);
    if (!candidate->isOpen()) {
      const QString err = candidate->errorString();
      emit loggingChanged(m_logging);
      emit error(tr("Could not start recording: %1").arg(err));
      return;
    }
    logger = std::move(candidate);
    if (m_currentFilePath != logger->displayPath()) {
      m_currentFilePath = logger->displayPath();
      emit currentFilePathChanged(m_currentFilePath);
    }
    connect(model.get(), &Model::updated, this, &DataLogger::log);
    elapsed.start();
  } else {
    disconnect(model.get(), &Model::updated, this, &DataLogger::log);
    logger.reset();
  }

  m_logging = logging;
  emit loggingChanged(m_logging);
}

void DataLogger::setStartTime(qint64 startTime) {
  if (m_startTime == startTime)
    return;

  m_startTime = startTime;
  emit startTimeChanged(m_startTime);
}

void DataLogger::setElapsedTime(qint64 elapsedTime) {
  if (m_elapsedTime == elapsedTime)
    return;

  m_elapsedTime = elapsedTime;
  emit elapsedTimeChanged(m_elapsedTime);
}

void DataLogger::log() {
  if (!logger || !logger->isOpen()) {
    return;
  }
  qint64 timestamp = m_startTime + elapsed.elapsed();
  logger->stream << QString("%1,%2%3,%4,%5,%6,%7,%8,%9\n")
                        .arg(timestamp)
                        .arg(m_hasLocation
                                 ? QString("%1,%2,%3,%4,")
                                       .arg(model->latitude(), 0, 'f', 10)
                                       .arg(model->longitude(), 0, 'f', 10)
                                       .arg(model->altitude(), 0, 'f', 10)
                                       .arg(model->bearing(), 0, 'f', 10)
                                 : QString())
                        .arg(model->speed(), 0, 'f', 2)
                        .arg(model->brake(), 0, 'f', 2)
                        .arg(model->steeringAngle(), 0, 'f', 2)
                        .arg(model->throttle(), 0, 'f', 4)
                        .arg(model->rpm(), 0, 'f', 0)
                        .arg(model->yaw(), 0, 'f', 4)
                        .arg(model->latg(), 0, 'f', 4);
  logger->stream.flush();
  setElapsedTime(elapsed.elapsed());
}
