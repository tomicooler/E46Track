#ifndef REPLAYMODEL_H
#define REPLAYMODEL_H

#include <QByteArray>
#include <QFile>
#include <QList>
#include <QObject>
#include <QUrl>

#include <atomic>
#include <optional>
#include <thread>

#include "dashboardrenderer.h"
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
  Q_PROPERTY(int exportStartIndex READ exportStartIndex WRITE
                 setExportStartIndex NOTIFY exportRangeChanged)
  Q_PROPERTY(int exportEndIndex READ exportEndIndex WRITE setExportEndIndex
                 NOTIFY exportRangeChanged)
  Q_PROPERTY(int exportRangeFrameCount READ exportRangeFrameCount NOTIFY
                 exportRangeChanged)
  Q_PROPERTY(qint64 exportRangeDurationMs READ exportRangeDurationMs NOTIFY
                 exportRangeChanged)
  Q_PROPERTY(bool exporting READ exporting NOTIFY exportingChanged)
  Q_PROPERTY(int exportCurrentFrame READ exportCurrentFrame NOTIFY
                 exportProgressChanged)
  Q_PROPERTY(int exportTotalFrames READ exportTotalFrames NOTIFY
                 exportProgressChanged)
  Q_PROPERTY(double exportProgress READ exportProgress NOTIFY
                 exportProgressChanged)
  Q_PROPERTY(QString exportStatusText READ exportStatusText NOTIFY
                 exportProgressChanged)
  Q_PROPERTY(QString lastExportPath READ lastExportPath NOTIFY
                 lastExportChanged)
  Q_PROPERTY(bool canShareExport READ canShareExport NOTIFY lastExportChanged)
  Q_PROPERTY(bool bundleExportAsZip READ bundleExportAsZip CONSTANT)
  Q_PROPERTY(bool ffmpegAvailable READ ffmpegAvailable CONSTANT)

public:
  static constexpr int kDefaultFramesPerDirectory = 1000;

  explicit ReplayModel(QObject *parent = nullptr);
  ~ReplayModel() override;

  Q_INVOKABLE QUrl directory();
  Q_INVOKABLE QString exportDirectory();
  Q_INVOKABLE void loadUrl(const QUrl &url);
  Q_INVOKABLE void next();
  Q_INVOKABLE void prev();
  Q_INVOKABLE void playPause();
  Q_INVOKABLE void writeFFmpegHelper();
  Q_INVOKABLE void currentFrameExported(const QString &frameFilename);

  Q_INVOKABLE void resetExportRange();
  Q_INVOKABLE qint64 timestampAt(int index) const;
  Q_INVOKABLE bool startExport(int width = 400, int height = 472,
                               bool chartVisible = true,
                               bool horizontalLayout = false,
                               int fromIndex = -1, int toIndex = -1);
  Q_INVOKABLE bool startZipExportToFile(const QString &zipPath, int width = 400,
                                        int height = 472,
                                        bool chartVisible = true,
                                        bool horizontalLayout = false,
                                        int fromIndex = -1, int toIndex = -1);
  Q_INVOKABLE void cancelExport();
  Q_INVOKABLE bool shareLastExport();

  void setFramesPerDirectory(int framesPerDirectory);
  int framesPerDirectory() const;
  void setPreferFfmpegPipe(bool prefer);
  bool preferFfmpegPipe() const;

  Model *model();
  TelemetryHistory *history();
  int chartWindowSeconds() const;
  int index() const;
  int size() const;
  bool hasSpeed() const;
  bool hasBrake() const;
  bool hasYaw() const;
  bool hasLatg() const;
  int exportStartIndex() const;
  int exportEndIndex() const;
  int exportRangeFrameCount() const;
  qint64 exportRangeDurationMs() const;
  bool exporting() const;
  int exportCurrentFrame() const;
  int exportTotalFrames() const;
  double exportProgress() const;
  QString exportStatusText() const;
  QString lastExportPath() const;
  bool canShareExport() const;
  bool bundleExportAsZip() const;
  bool ffmpegAvailable() const;

public slots:
  void setIndex(int index);
  void setChartWindowSeconds(int seconds);
  void setExportStartIndex(int index);
  void setExportEndIndex(int index);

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
  void exportRangeChanged();
  void exportingChanged(bool exporting);
  void exportProgressChanged();
  void exportFinished(const QString &exportedPath, bool canShare);
  void lastExportChanged();

private:
  enum class ExportTarget {
    FfmpegWebm,
    Folder,
    Zip,
  };

  struct ExportJob {
    ExportTarget target{ExportTarget::Folder};
    DashboardRenderer::Config renderConfig;
    QList<Model::Data> sequence;
    int startIndex{0};
    int endIndex{0};
    int framesPerDirectory{kDefaultFramesPerDirectory};
    QString ffmpegExecutable;
    QString outputPath;
    QString displayPath;
    QString androidUri;
    int androidFd{-1};
  };

  DashboardRenderer::Config buildRenderConfig(int width, int height,
                                              bool chartVisible,
                                              bool horizontalLayout) const;
  void launchExportJob(ExportJob job);
  void runExportWorker(ExportJob job);
  void joinExportThread();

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

  int m_exportStartIndex{0};
  int m_exportEndIndex{0};
  int m_framesPerDirectory{kDefaultFramesPerDirectory};
  bool m_preferFfmpegPipe{true};

  bool m_exporting{false};
  int m_exportCurrentFrame{0};
  int m_exportTotalFrames{0};
  QString m_exportStatusText;
  QString m_lastExportPath;
  QString m_lastExportUri;
  std::atomic<bool> m_exportCancel{false};
  std::thread m_exportThread;
};

#endif // REPLAYMODEL_H
