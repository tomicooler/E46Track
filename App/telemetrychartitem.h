#ifndef TELEMETRYCHARTITEM_H
#define TELEMETRYCHARTITEM_H

#include <QColor>
#include <QPointer>
#include <QQuickPaintedItem>

#include "telemetryhistory.h"

// Minimal synchronous QQuickPaintedItem rendering live/replay telemetry traces:
//   - Background layer (full height): Speed (BMW M Light Blue)
//   - Foreground stacked layers (in front of Speed):
//       * Upper band: Throttle % (BMW M Darker Blue)
//       * Lower band: Brake bar  (BMW M Red, hidden when unavailable)
//   - Right edge: current value + unit in each trace's matching color.
class TelemetryChartItem : public QQuickPaintedItem {
  Q_OBJECT

  Q_PROPERTY(TelemetryHistory *history READ history WRITE setHistory NOTIFY
                 historyChanged)
  Q_PROPERTY(bool showSpeed READ showSpeed WRITE setShowSpeed NOTIFY
                 showSpeedChanged)
  Q_PROPERTY(bool showThrottle READ showThrottle WRITE setShowThrottle NOTIFY
                 showThrottleChanged)
  Q_PROPERTY(bool showBrake READ showBrake WRITE setShowBrake NOTIFY
                 showBrakeChanged)
  Q_PROPERTY(QColor speedColor READ speedColor WRITE setSpeedColor NOTIFY
                 colorsChanged)
  Q_PROPERTY(QColor throttleColor READ throttleColor WRITE setThrottleColor
                 NOTIFY colorsChanged)
  Q_PROPERTY(QColor brakeColor READ brakeColor WRITE setBrakeColor NOTIFY
                 colorsChanged)

public:
  explicit TelemetryChartItem(QQuickItem *parent = nullptr);

  TelemetryHistory *history() const;
  void setHistory(TelemetryHistory *history);

  bool showSpeed() const;
  void setShowSpeed(bool show);

  bool showThrottle() const;
  void setShowThrottle(bool show);

  bool showBrake() const;
  void setShowBrake(bool show);

  QColor speedColor() const;
  void setSpeedColor(const QColor &color);

  QColor throttleColor() const;
  void setThrottleColor(const QColor &color);

  QColor brakeColor() const;
  void setBrakeColor(const QColor &color);

  void paint(QPainter *painter) override;

  static void paintChart(QPainter *painter, const QRectF &bounds,
                         const QList<TelemetrySample> &samples, qint64 windowMs,
                         qint64 endTs, bool showSpeed, bool showThrottle,
                         bool showBrake, const QColor &speedColor,
                         const QColor &throttleColor, const QColor &brakeColor);

signals:
  void historyChanged();
  void showSpeedChanged(bool show);
  void showThrottleChanged(bool show);
  void showBrakeChanged(bool show);
  void colorsChanged();

private:
  QPointer<TelemetryHistory> m_history;
  bool m_showSpeed{true};
  bool m_showThrottle{true};
  bool m_showBrake{true};

  // High-contrast BMW M palette on dark translucent backdrop:
  // Light Blue (Speed), Cobalt Blue (Throttle), Red (Brake)
  QColor m_speedColor{QStringLiteral("#29B6F6")};
  QColor m_throttleColor{QStringLiteral("#4C8DFF")};
  QColor m_brakeColor{QStringLiteral("#FF3B47")};
};

#endif // TELEMETRYCHARTITEM_H
