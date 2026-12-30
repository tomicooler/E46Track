#include "telemetrychartitem.h"

#include <QFont>
#include <QPainter>
#include <QPainterPath>
#include <QPen>

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

namespace {

struct LaneSpec {
  QString title;
  QColor color;
  double weight;
  double minVal;
  double maxVal;
  std::function<double(const TelemetrySample &)> extractor;
  std::function<QString(double)> valueFormatter;
};

double computeNiceCeiling(double peak, double minCeiling, double step) {
  if (peak <= minCeiling) {
    return minCeiling;
  }
  return std::ceil(peak / step) * step;
}

} // namespace

TelemetryChartItem::TelemetryChartItem(QQuickItem *parent)
    : QQuickPaintedItem(parent) {
  setAntialiasing(true);
  setOpaquePainting(false);
}

TelemetryHistory *TelemetryChartItem::history() const { return m_history.data(); }

void TelemetryChartItem::setHistory(TelemetryHistory *history) {
  if (m_history == history) {
    return;
  }
  if (m_history) {
    disconnect(m_history, nullptr, this, nullptr);
  }
  m_history = history;
  if (m_history) {
    connect(m_history, &TelemetryHistory::historyChanged, this,
            [this]() { update(); });
  }
  emit historyChanged();
  update();
}

bool TelemetryChartItem::showSpeed() const { return m_showSpeed; }

void TelemetryChartItem::setShowSpeed(bool show) {
  if (m_showSpeed == show) {
    return;
  }
  m_showSpeed = show;
  emit showSpeedChanged(m_showSpeed);
  update();
}

bool TelemetryChartItem::showThrottle() const { return m_showThrottle; }

void TelemetryChartItem::setShowThrottle(bool show) {
  if (m_showThrottle == show) {
    return;
  }
  m_showThrottle = show;
  emit showThrottleChanged(m_showThrottle);
  update();
}

bool TelemetryChartItem::showBrake() const { return m_showBrake; }

void TelemetryChartItem::setShowBrake(bool show) {
  if (m_showBrake == show) {
    return;
  }
  m_showBrake = show;
  emit showBrakeChanged(m_showBrake);
  update();
}

QColor TelemetryChartItem::speedColor() const { return m_speedColor; }

void TelemetryChartItem::setSpeedColor(const QColor &color) {
  if (m_speedColor == color) {
    return;
  }
  m_speedColor = color;
  emit colorsChanged();
  update();
}

QColor TelemetryChartItem::throttleColor() const { return m_throttleColor; }

void TelemetryChartItem::setThrottleColor(const QColor &color) {
  if (m_throttleColor == color) {
    return;
  }
  m_throttleColor = color;
  emit colorsChanged();
  update();
}

QColor TelemetryChartItem::brakeColor() const { return m_brakeColor; }

void TelemetryChartItem::setBrakeColor(const QColor &color) {
  if (m_brakeColor == color) {
    return;
  }
  m_brakeColor = color;
  emit colorsChanged();
  update();
}

void TelemetryChartItem::paint(QPainter *painter) {
  const QList<TelemetrySample> emptySamples;
  const QList<TelemetrySample> &samples =
      m_history ? m_history->samples() : emptySamples;
  const qint64 windowMs =
      m_history ? m_history->windowMs()
                : static_cast<qint64>(TelemetryHistory::kDefaultWindowSeconds) *
                      1000;
  const qint64 endTs = m_history ? m_history->endTimestampMs() : 0;
  paintChart(painter, boundingRect(), samples, windowMs, endTs, m_showSpeed,
             m_showThrottle, m_showBrake, m_speedColor, m_throttleColor,
             m_brakeColor);
}

void TelemetryChartItem::paintChart(
    QPainter *painter, const QRectF &bounds,
    const QList<TelemetrySample> &samples, qint64 windowMs, qint64 endTs,
    bool showSpeed, bool showThrottle, bool showBrake, const QColor &speedColor,
    const QColor &throttleColor, const QColor &brakeColor) {
  if (bounds.width() < 24.0 || bounds.height() < 20.0) {
    return;
  }

  painter->save();
  painter->setRenderHint(QPainter::Antialiasing, true);
  painter->setRenderHint(QPainter::TextAntialiasing, true);

  const qint64 startTs = endTs - windowMs;

  double peakSpeed = 0.0;
  double peakBrake = 0.0;
  for (const TelemetrySample &s : samples) {
    peakSpeed = std::max(peakSpeed, s.speedKmh);
    peakBrake = std::max(peakBrake, s.brakeBar);
  }

  std::vector<LaneSpec> lanes;
  if (showSpeed) {
    const double speedCeil = computeNiceCeiling(peakSpeed, 200.0, 50.0);
    lanes.push_back(LaneSpec{
        QStringLiteral("SPEED, km/h"),
        speedColor,
        1.35,
        0.0,
        speedCeil,
        [](const TelemetrySample &s) { return s.speedKmh; },
        [](double v) { return QString::number(std::lround(v)); },
    });
  }
  if (showThrottle) {
    lanes.push_back(LaneSpec{
        QStringLiteral("THROTTLE, %"),
        throttleColor,
        1.0,
        0.0,
        100.0,
        [](const TelemetrySample &s) { return s.throttlePct; },
        [](double v) { return QString::number(std::lround(v)); },
    });
  }
  if (showBrake) {
    const double brakeCeil = computeNiceCeiling(peakBrake, 100.0, 25.0);
    lanes.push_back(LaneSpec{
        QStringLiteral("BRAKE, bar"),
        brakeColor,
        1.0,
        0.0,
        brakeCeil,
        [](const TelemetrySample &s) { return s.brakeBar; },
        [](double v) { return QString::number(std::lround(v)); },
    });
  }

  if (lanes.empty()) {
    painter->restore();
    return;
  }

  const double padY = std::clamp(bounds.height() * 0.05, 5.0, 10.0);
  const double laneGap = std::clamp(bounds.height() * 0.04, 3.0, 8.0);
  const double penWidth = std::clamp(bounds.height() * 0.018, 1.8, 3.0);
  const double padX = std::clamp(bounds.width() * 0.025, 6.0, 12.0);

  // Unified dark smoked-gray translucent backdrop so traces and labels stay
  // legible over both dark cabin and bright outdoor track video.
  painter->setPen(Qt::NoPen);
  painter->setBrush(QColor(56, 61, 71, 218));
  painter->drawRoundedRect(bounds, 8.0, 8.0);

  const double fontPx =
      std::clamp(std::min(bounds.height() * 0.085, bounds.width() * 0.04),
                 8.0, 13.0);
  QFont headerFont = painter->font();
  headerFont.setPixelSize(static_cast<int>(std::lround(fontPx)));
  headerFont.setBold(true);
  painter->setFont(headerFont);
  const double headerH = fontPx + 3.0;

  double totalWeight = 0.0;
  for (const LaneSpec &lane : lanes) {
    totalWeight += lane.weight;
  }
  const double availH =
      bounds.height() - padY * 2.0 -
      laneGap * static_cast<double>(lanes.size() - 1);

  const TelemetrySample latest =
      samples.isEmpty() ? TelemetrySample{} : samples.last();

  double cursorY = bounds.top() + padY;
  for (const LaneSpec &lane : lanes) {
    const double laneH = std::max(headerH + 8.0, availH * (lane.weight / totalWeight));
    const QRectF headerRect(bounds.left() + padX, cursorY,
                            std::max(10.0, bounds.width() - padX * 2.0),
                            headerH);
    const QRectF plotRect(bounds.left() + padX, cursorY + headerH,
                          std::max(10.0, bounds.width() - padX * 2.0),
                          std::max(6.0, laneH - headerH - 2.0));
    cursorY += laneH + laneGap;

    // Header row: title on left, live numeric readout on right
    painter->setPen(lane.color);
    painter->drawText(headerRect, Qt::AlignLeft | Qt::AlignVCenter, lane.title);
    painter->drawText(headerRect, Qt::AlignRight | Qt::AlignVCenter,
                      lane.valueFormatter(lane.extractor(latest)));

    // Trace line spanning full width (no box, no helper/grid lines)
    if (!samples.isEmpty() && windowMs > 0) {
      painter->save();
      painter->setClipRect(
          plotRect.adjusted(-penWidth, -penWidth, penWidth, penWidth));

      QPainterPath path;
      QPointF lastPt;
      bool started = false;
      for (const TelemetrySample &s : samples) {
        const double fracX =
            static_cast<double>(s.timestampMs - startTs) /
            static_cast<double>(windowMs);
        const double x = plotRect.left() + fracX * plotRect.width();
        const double fracY = std::clamp(
            (lane.extractor(s) - lane.minVal) / (lane.maxVal - lane.minVal),
            0.0, 1.0);
        const double y = plotRect.bottom() - fracY * plotRect.height();

        const QPointF pt(x, y);
        if (!started) {
          path.moveTo(pt);
          started = true;
        } else {
          path.lineTo(pt);
        }
        lastPt = pt;
      }

      if (started) {
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(lane.color, penWidth, Qt::SolidLine, Qt::RoundCap,
                             Qt::RoundJoin));
        painter->drawPath(path);

        painter->setPen(Qt::NoPen);
        painter->setBrush(lane.color);
        painter->drawEllipse(lastPt, penWidth * 1.05, penWidth * 1.05);
      }

      painter->restore();
    }
  }

  painter->restore();
}
