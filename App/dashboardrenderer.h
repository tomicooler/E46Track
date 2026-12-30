#ifndef DASHBOARDRENDERER_H
#define DASHBOARDRENDERER_H

#include <QFont>
#include <QImage>
#include <QList>

#include "model.h"
#include "telemetryhistory.h"

class DashboardRenderer {
public:
  struct Config {
    int width{400};
    int height{472};
    bool chartVisible{true};
    bool horizontalLayout{false};
    bool hasSpeed{true};
    bool hasBrake{true};
    bool hasYaw{true};
    bool hasLatg{true};
    double steeringRatio{SlipAngle::kDefaultSteeringRatio};
    int chartWindowSeconds{TelemetryHistory::kDefaultWindowSeconds};
    QFont baseFont;
  };

  // Pre-warms Qt's font database / FreeType glyph cache on the GUI thread
  // before dispatching parallel offscreen worker threads.
  static void warmUpFontCache(const QFont &baseFont);

  // Slices the rolling [endTs - windowMs, endTs] telemetry history window
  // directly from a replay sequence without allocating a QObject.
  static QList<TelemetrySample>
  buildHistorySlice(const QList<Model::Data> &sequence, int currentIndex,
                    qint64 windowMs);

  // Thread-safe offscreen QPainter render matching DashboardForm.ui.qml.
  static QImage renderFrame(const Config &config, const Model::Data &data,
                            const QList<TelemetrySample> &historySamples);
};

#endif // DASHBOARDRENDERER_H
