#include "dashboardrenderer.h"

#include "arcpedalitem.h"
#include "slipangle.h"
#include "telemetrychartitem.h"

#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPen>

#include <algorithm>
#include <cmath>

namespace {

const QColor kDarkGray(56, 61, 71, 218);
const QColor kDarkGrayOpaque(56, 61, 71, 255);
constexpr double kDarkGrayOpacity = 218.0 / 255.0;
const QColor kWheelBlack(QStringLiteral("#0D0F12"));
const QColor kSpeedBlue(QStringLiteral("#29B6F6"));
const QColor kThrottleBlue(QStringLiteral("#4C8DFF"));
const QColor kBrakeRed(QStringLiteral("#FF3B47"));
const QColor kLightText(QStringLiteral("#F0F4F8"));
const QColor kTextOutline(13, 15, 20, 230);

const QColor kSlipOptimal(QStringLiteral("#66BB6A"));
const QColor kSlipMild(QStringLiteral("#FFD54F"));
const QColor kSlipHigh(QStringLiteral("#FFA726"));
const QColor kSlipExcessive(QStringLiteral("#EF5350"));
const QColor kSlipInactive(QStringLiteral("#A0A8B4"));

double mapLinear(double value, double inMin, double inMax, double outMin,
                 double outMax) {
  if (inMax <= inMin) {
    return outMin;
  }
  const double t = (value - inMin) / (inMax - inMin);
  return std::clamp(outMin + t * (outMax - outMin), outMin, outMax);
}

QFont makeBoldFont(const QFont &baseFont, double pointSize) {
  QFont f = baseFont;
  f.setBold(true);
  f.setPointSizeF(pointSize);
  return f;
}

void drawOutlinedCenteredText(QPainter *painter, const QRectF &rect,
                              const QFont &font, const QString &text,
                              const QColor &fillColor,
                              const QColor &outlineColor) {
  painter->save();
  painter->setFont(font);
  painter->setPen(outlineColor);
  for (const QPointF &offset :
       {QPointF(-1, 0), QPointF(1, 0), QPointF(0, -1), QPointF(0, 1)}) {
    painter->drawText(rect.translated(offset), Qt::AlignCenter, text);
  }
  painter->setPen(fillColor);
  painter->drawText(rect, Qt::AlignCenter, text);
  painter->restore();
}

void paintSteeringWheel(QPainter *painter, const QRectF &rect,
                        double wheelAngleDeg, const QFont &baseFont) {
  const double w = rect.width();
  const double rimW = w / 10.0;
  const double outW = std::max(2.0, w * 0.025);
  const double hubD = w / 3.0;
  const double spokeSpan = std::max(0.0, w - rimW - outW * 2.0);
  const double cx = w * 0.5;
  const double cy = w * 0.5;

  // Pass 1: Draw the unified opaque dark-gray silhouette into a local scratch
  // image and composite once at kDarkGrayOpacity so overlapping junctions never
  // double-blend.
  const int scratchDim = std::max(4, static_cast<int>(std::ceil(w)) + 4);
  QImage outlineImg(scratchDim, scratchDim,
                    QImage::Format_ARGB32_Premultiplied);
  outlineImg.fill(Qt::transparent);
  {
    QPainter op(&outlineImg);
    op.setRenderHint(QPainter::Antialiasing, true);
    op.translate(scratchDim * 0.5, scratchDim * 0.5);

    const double outerRingStroke = rimW + outW * 2.0;
    const double outerRingR = w * 0.5 - outerRingStroke * 0.5;
    op.setBrush(Qt::NoBrush);
    op.setPen(QPen(kDarkGrayOpaque, outerRingStroke, Qt::SolidLine,
                   Qt::FlatCap, Qt::RoundJoin));
    op.drawEllipse(QPointF(0.0, 0.0), outerRingR, outerRingR);

    op.setPen(Qt::NoPen);
    op.setBrush(kDarkGrayOpaque);
    op.drawRect(QRectF(-spokeSpan * 0.5, -(rimW * 0.5 + outW), spokeSpan,
                       rimW + outW * 2.0));
    op.drawRect(
        QRectF(-(rimW * 0.5 + outW), 0.0, rimW + outW * 2.0, spokeSpan * 0.5));
    const double hubOutR = hubD * 0.5 + outW;
    op.drawEllipse(QPointF(0.0, 0.0), hubOutR, hubOutR);
    op.end();
  }

  painter->save();
  painter->translate(rect.center());
  painter->rotate(wheelAngleDeg);

  painter->save();
  painter->setOpacity(kDarkGrayOpacity);
  painter->drawImage(QPointF(-scratchDim * 0.5, -scratchDim * 0.5), outlineImg);
  painter->restore();

  // Pass 2: Seamless black steering wheel on top of all outlines
  const double blackRingR = w * 0.5 - outW - rimW * 0.5;
  painter->setBrush(Qt::NoBrush);
  painter->setPen(
      QPen(kWheelBlack, rimW, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
  painter->drawEllipse(QPointF(0.0, 0.0), blackRingR, blackRingR);

  painter->setPen(Qt::NoPen);
  painter->setBrush(kWheelBlack);
  painter->drawRect(QRectF(-spokeSpan * 0.5, -rimW * 0.5, spokeSpan, rimW));
  painter->drawRect(QRectF(-rimW * 0.5, 0.0, rimW, spokeSpan * 0.5));
  painter->drawEllipse(QPointF(0.0, 0.0), hubD * 0.5, hubD * 0.5);

  // Red motorsport 12 o'clock center stripe across top black rim
  const double stripeW = std::max(2.0, rimW * 0.38);
  painter->setBrush(kBrakeRed);
  painter->drawRect(
      QRectF(-stripeW * 0.5, -w * 0.5 + outW, stripeW, rimW));

  // Un-rotated center steering angle label
  painter->rotate(-wheelAngleDeg);
  const double ptSize = std::max(4.0, w / 14.0);
  painter->setFont(makeBoldFont(baseFont, ptSize));
  painter->setPen(Qt::white);
  const QString angleText =
      QStringLiteral("%1°").arg(std::lround(wheelAngleDeg));
  painter->drawText(QRectF(-cx, -cy, w, w), Qt::AlignCenter, angleText);

  painter->restore();
}

void paintYawIndicator(QPainter *painter, const QRectF &yawRect,
                       double yawDisplayDeg, const QFont &baseFont) {
  const double w = yawRect.width();
  const double arrowD = w / 10.0;
  const double borderW = std::max(2.0, arrowD * 0.14);
  const double fontPt = std::max(4.0, w / 24.0);
  const QFont labelFont = makeBoldFont(baseFont, fontPt);

  painter->save();
  painter->translate(yawRect.center());
  painter->rotate(yawDisplayDeg);

  // Black circle with unified dark-gray outline at top of yaw ring
  const QRectF arrowRect(-arrowD * 0.5, -w * 0.5, arrowD, arrowD);
  painter->setBrush(kWheelBlack);
  painter->setPen(QPen(kDarkGray, borderW));
  painter->drawEllipse(
      arrowRect.adjusted(borderW * 0.5, borderW * 0.5, -borderW * 0.5,
                         -borderW * 0.5));

  painter->setFont(labelFont);
  painter->setPen(Qt::white);
  painter->drawText(arrowRect, Qt::AlignCenter, QStringLiteral("↑"));

  // Yaw readout pill right below the arrow circle
  const QString yawText =
      QStringLiteral("%1 °/s").arg(std::lround(std::abs(yawDisplayDeg)));
  const QFontMetricsF fm(labelFont);
  const double pillW = fm.horizontalAdvance(yawText) + 10.0;
  const double pillH = fm.height() + 4.0;
  const QRectF pillRect(-pillW * 0.5, arrowRect.bottom() + 2.0, pillW, pillH);

  painter->setPen(Qt::NoPen);
  painter->setBrush(kDarkGray);
  painter->drawRoundedRect(pillRect, pillH * 0.5, pillH * 0.5);

  painter->setPen(kLightText);
  painter->drawText(pillRect, Qt::AlignCenter, yawText);

  painter->restore();
}

void paintRpmBar(QPainter *painter, const QRectF &rect, double rpm,
                 const QFont &baseFont) {
  const double radius = rect.height() * 0.5;
  const double frac = std::clamp(rpm / 8200.0, 0.0, 1.0);

  painter->save();
  QPainterPath pillPath;
  pillPath.addRoundedRect(rect, radius, radius);
  painter->setClipPath(pillPath);

  painter->setPen(Qt::NoPen);
  painter->setBrush(kDarkGray);
  painter->drawRect(rect);

  if (frac > 0.001) {
    QLinearGradient grad(rect.left(), rect.top(), rect.right(), rect.top());
    grad.setColorAt(0.0, QColor(QStringLiteral("#F5B041")));
    grad.setColorAt(0.55, QColor(QStringLiteral("#F39C12")));
    grad.setColorAt(0.82, QColor(QStringLiteral("#EF6C00")));
    grad.setColorAt(1.0, QColor(QStringLiteral("#E7222E")));

    const QRectF fillRect(rect.left(), rect.top(), rect.width() * frac,
                          rect.height());
    painter->setBrush(grad);
    painter->drawRect(fillRect);
  }
  painter->restore();

  const double ptSize = std::max(4.0, rect.height() * 0.5);
  drawOutlinedCenteredText(painter, rect, makeBoldFont(baseFont, ptSize),
                           QString::number(static_cast<int>(rpm)), Qt::white,
                           kTextOutline);
}

void paintLatGBar(QPainter *painter, const QRectF &rect, double latg,
                  const QFont &baseFont) {
  const double radius = rect.height() * 0.5;

  painter->save();
  QPainterPath pillPath;
  pillPath.addRoundedRect(rect, radius, radius);
  painter->setClipPath(pillPath);

  painter->setPen(Qt::NoPen);
  painter->setBrush(kDarkGray);
  painter->drawRect(rect);

  const double halfW = rect.width() * 0.5;
  const double mag = std::clamp(std::abs(latg), 0.0, 1.0);
  if (mag > 0.001) {
    QLinearGradient grad(rect.left(), rect.top(), rect.right(), rect.top());
    grad.setColorAt(0.0, QColor(QStringLiteral("#E7222E")));
    grad.setColorAt(0.2, QColor(QStringLiteral("#EF6C00")));
    grad.setColorAt(0.5, QColor(QStringLiteral("#F5B041")));
    grad.setColorAt(0.8, QColor(QStringLiteral("#EF6C00")));
    grad.setColorAt(1.0, QColor(QStringLiteral("#E7222E")));

    const double fillW = halfW * mag;
    const QRectF fillRect =
        latg < 0.0 ? QRectF(rect.left() + halfW - fillW, rect.top(), fillW,
                            rect.height())
                   : QRectF(rect.left() + halfW, rect.top(), fillW,
                            rect.height());
    painter->setBrush(grad);
    painter->drawRect(fillRect);
  }
  painter->restore();

  const double ptSize = std::max(4.0, rect.height() * 0.5);
  drawOutlinedCenteredText(
      painter, rect, makeBoldFont(baseFont, ptSize),
      QStringLiteral("%1 g").arg(QString::number(latg, 'f', 2)), Qt::white,
      kTextOutline);
}

void paintSlipAnglePill(QPainter *painter, const QRectF &rect, double slipAngle,
                        bool active, const QFont &baseFont) {
  const double radius = rect.height() * 0.5;
  painter->save();
  painter->setPen(Qt::NoPen);
  painter->setBrush(kDarkGray);
  painter->drawRoundedRect(rect, radius, radius);

  const double valuePt = std::max(5.0, rect.height() * 0.52);
  const double tagPt = std::max(5.0, rect.height() * 0.45);
  const double sideMargin = rect.height() * 0.45;

  if (!active) {
    painter->setFont(makeBoldFont(baseFont, valuePt));
    painter->setPen(kSlipInactive);
    painter->drawText(rect, Qt::AlignCenter, QStringLiteral("--"));
    painter->restore();
    return;
  }

  const double absAngle = std::abs(slipAngle);
  QColor color = kSlipOptimal;
  if (absAngle <= 2.0) {
    color = kSlipOptimal;
  } else if (absAngle <= 4.0) {
    color = kSlipMild;
  } else if (absAngle <= 7.0) {
    color = kSlipHigh;
  } else {
    color = kSlipExcessive;
  }

  painter->setPen(color);
  painter->setFont(makeBoldFont(baseFont, valuePt));
  painter->drawText(
      rect, Qt::AlignCenter,
      QStringLiteral("%1°").arg(QString::number(absAngle, 'f', 1)));

  painter->setFont(makeBoldFont(baseFont, tagPt));
  const QRectF insetRect = rect.adjusted(sideMargin, 0.0, -sideMargin, 0.0);
  if (slipAngle <= -0.1) {
    painter->drawText(insetRect, Qt::AlignLeft | Qt::AlignVCenter,
                      QStringLiteral("OVERSTEER"));
  } else if (slipAngle >= 0.1) {
    painter->drawText(insetRect, Qt::AlignRight | Qt::AlignVCenter,
                      QStringLiteral("UNDERSTEER"));
  }

  painter->restore();
}

QString formatElapsedMs(qint64 ms) {
  const qint64 clamped = std::max<qint64>(0, ms);
  const qint64 minutes = (clamped / 60000) % 60;
  const qint64 seconds = (clamped / 1000) % 60;
  const qint64 millis = clamped % 1000;
  return QStringLiteral("%1:%2.%3")
      .arg(minutes, 2, 10, QLatin1Char('0'))
      .arg(seconds, 2, 10, QLatin1Char('0'))
      .arg(millis, 3, 10, QLatin1Char('0'));
}

} // namespace

void DashboardRenderer::warmUpFontCache(const QFont &baseFont) {
  QImage img(64, 32, QImage::Format_ARGB32_Premultiplied);
  img.fill(Qt::transparent);
  QPainter p(&img);
  p.setFont(makeBoldFont(baseFont, 10.0));
  p.drawText(img.rect(), Qt::AlignCenter,
             QStringLiteral("0123456789.-°/sgkmh%↑OVERSTEERUNDERSTEER"));
  p.end();
}

QList<TelemetrySample>
DashboardRenderer::buildHistorySlice(const QList<Model::Data> &sequence,
                                     int currentIndex, qint64 windowMs) {
  QList<TelemetrySample> out;
  if (sequence.isEmpty() || currentIndex < 0 ||
      currentIndex >= sequence.size()) {
    return out;
  }

  const qint64 endTs = sequence.at(currentIndex).timestamp;
  const qint64 cutoffTs = endTs - windowMs;

  auto firstIt = std::lower_bound(
      sequence.cbegin(), sequence.cbegin() + currentIndex + 1, cutoffTs,
      [](const Model::Data &d, qint64 ts) { return d.timestamp < ts; });
  int firstIdx = static_cast<int>(firstIt - sequence.cbegin());
  if (firstIdx > 0 && sequence.at(firstIdx).timestamp > cutoffTs) {
    --firstIdx; // Keep one left anchor for smooth left-edge trace
  }

  out.reserve(currentIndex - firstIdx + 1);
  for (int i = firstIdx; i <= currentIndex; ++i) {
    const Model::Data &d = sequence.at(i);
    out.append(TelemetrySample{
        d.timestamp,
        std::max(0.0, d.speed),
        TelemetryHistory::throttleVoltsToPercent(d.throttle),
        std::max(0.0, d.brake),
    });
  }
  return out;
}

void DashboardRenderer::paint(QPainter *painter, const Config &config,
                              const Model::Data &data,
                              const QList<TelemetrySample> &historySamples) {
  if (!painter || config.width < 64 || config.height < 64) {
    return;
  }

  painter->save();
  painter->setRenderHint(QPainter::Antialiasing, true);
  painter->setRenderHint(QPainter::TextAntialiasing, true);

  const double W = static_cast<double>(config.width);
  const double H = static_cast<double>(config.height);
  const bool sideBySide = config.chartVisible && config.horizontalLayout;
  const double sideGap = 12.0;
  const double sideGaugeSize =
      std::max(80.0, std::min(H, (W - sideGap - 16.0) * 0.48));
  const double sideChartW = std::max(
      100.0, std::min(W - sideGaugeSize - sideGap - 16.0, sideGaugeSize * 1.15));
  const double sideGroupLeft = (W - (sideChartW + sideGap + sideGaugeSize)) * 0.5;

  const double vertChartH = config.chartVisible ? std::max(76.0, H * 0.30) : 0.0;
  const QRectF gaugeArea =
      sideBySide
          ? QRectF(sideGroupLeft + sideChartW + sideGap,
                   (H - sideGaugeSize) * 0.5, sideGaugeSize, sideGaugeSize)
          : (config.chartVisible
                 ? QRectF(0.0, 6.0 + vertChartH, W,
                          std::max(60.0, H - (6.0 + vertChartH)))
                 : QRectF(0.0, 0.0, W, H));

  const double minSize = std::min(gaugeArea.width(), gaugeArea.height());
  const double wheelW = minSize * 0.39;
  const double wheelCenterX = gaugeArea.center().x();
  const double wheelCenterY =
      gaugeArea.center().y() +
      (config.chartVisible ? -wheelW * 0.14 : -wheelW * 0.22);
  const QRectF wheelRect(wheelCenterX - wheelW * 0.5,
                         wheelCenterY - wheelW * 0.5, wheelW, wheelW);

  const double yawSize = wheelW * 1.92;
  const QRectF yawRect(wheelCenterX - yawSize * 0.5,
                       wheelCenterY - yawSize * 0.5, yawSize, yawSize);

  const double arcSize = wheelW * 1.54;
  const QRectF arcRect(wheelCenterX - arcSize * 0.5,
                       wheelCenterY - arcSize * 0.5, arcSize, arcSize);

  const double rpmW = wheelW * 2.0;
  const double rpmH = wheelW * 0.13;
  const QRectF rpmRect(wheelCenterX - rpmW * 0.5,
                       wheelRect.bottom() + wheelW * 0.22, rpmW, rpmH);

  const QRectF latgRect(wheelCenterX - rpmW * 0.5,
                        rpmRect.bottom() + rpmH * 0.4, rpmW, rpmH);

  const bool slipVisible = config.slipAngleVisible && config.hasYaw;
  const double slipTop =
      (config.hasLatg ? latgRect.bottom() : rpmRect.bottom()) + rpmH * 0.35;
  const QRectF slipRect(wheelCenterX - rpmW * 0.5, slipTop, rpmW, rpmH);

  // Telemetry chart
  if (config.chartVisible) {
    QRectF chartRect;
    if (sideBySide) {
      const double clusterTop =
          config.hasYaw ? yawRect.top() : std::min(arcRect.top(), wheelRect.top());
      const double clusterBottom =
          slipVisible ? slipRect.bottom()
                      : (config.hasLatg ? latgRect.bottom() : rpmRect.bottom());
      chartRect = QRectF(sideGroupLeft, clusterTop, sideChartW,
                         std::max(60.0, clusterBottom - clusterTop));
    } else {
      chartRect = QRectF((W - rpmW) * 0.5, 6.0, rpmW, vertChartH);
    }

    const qint64 windowMs =
        static_cast<qint64>(config.chartWindowSeconds) * 1000;
    const qint64 endTs =
        historySamples.isEmpty() ? data.timestamp
                                 : historySamples.last().timestampMs;
    TelemetryChartItem::paintChart(painter, chartRect, historySamples, windowMs,
                                   endTs, config.hasSpeed, true,
                                   config.hasBrake, kSpeedBlue, kThrottleBlue,
                                   kBrakeRed);
  }

  // Yaw indicator ring
  if (config.hasYaw) {
    paintYawIndicator(painter, yawRect, -data.yaw, config.baseFont);
  }

  // Brake arc (left) & Throttle arc (right)
  if (config.hasBrake) {
    const double brakePos = mapLinear(data.brake, -0.07, 105.0, 0.0, 1.0);
    ArcPedalItem::paintArc(painter, arcRect, brakePos, 225.0, -90.0, 0.0,
                           kDarkGray, kBrakeRed);
  }
  const double throttlePos = mapLinear(data.throttle, 0.75, 3.94, 0.0, 1.0);
  ArcPedalItem::paintArc(painter, arcRect, throttlePos, -45.0, 90.0, 0.0,
                         kDarkGray, kThrottleBlue);

  // Steering wheel
  paintSteeringWheel(painter, wheelRect, -data.steeringAngle, config.baseFont);

  // RPM, Lateral G, Slip Angle bars
  paintRpmBar(painter, rpmRect, data.rpm, config.baseFont);
  if (config.hasLatg) {
    paintLatGBar(painter, latgRect, data.latg, config.baseFont);
  }
  if (slipVisible) {
    const double slipAngle = SlipAngle::calculate(
        data.steeringAngle, data.yaw, data.speed, config.steeringRatio);
    const bool slipActive = data.speed >= 15.0;
    paintSlipAnglePill(painter, slipRect, slipAngle, slipActive,
                       config.baseFont);
  }

  // Speed or elapsed-time pill when chart is hidden
  const bool showPill =
      !config.chartVisible && (config.hasSpeed || !config.hideSpeedWhenDisabled);
  if (showPill) {
    const double fontPt = std::max(6.0, minSize / 26.0);
    const QFont speedFont = makeBoldFont(config.baseFont, fontPt);
    const QString pillText =
        config.hasSpeed
            ? QStringLiteral("%1 km/h").arg(static_cast<int>(data.speed))
            : formatElapsedMs(config.elapsedMs);
    const QFontMetricsF fm(speedFont);
    const double pillW = fm.horizontalAdvance(pillText) + 20.0;
    const double pillH = fm.height() + 8.0;
    const double topAnchor =
        slipVisible ? slipRect.bottom()
                    : (config.hasLatg ? latgRect.bottom() : rpmRect.bottom());
    const QRectF pillRect(wheelCenterX - pillW * 0.5, topAnchor + rpmH * 0.45,
                          pillW, pillH);
    painter->setPen(Qt::NoPen);
    painter->setBrush(kDarkGray);
    painter->drawRoundedRect(pillRect, pillH * 0.5, pillH * 0.5);
    painter->setFont(speedFont);
    painter->setPen(kSpeedBlue);
    painter->drawText(pillRect, Qt::AlignCenter, pillText);
  }

  painter->restore();
}

QImage DashboardRenderer::renderFrame(
    const Config &config, const Model::Data &data,
    const QList<TelemetrySample> &historySamples) {
  Config normalized = config;
  normalized.width = std::max(64, config.width);
  normalized.height = std::max(64, config.height);

  QImage img(normalized.width, normalized.height,
             QImage::Format_ARGB32_Premultiplied);
  img.fill(Qt::transparent);

  QPainter painter(&img);
  paint(&painter, normalized, data, historySamples);
  painter.end();
  return img;
}
