#include "arcpedalitem.h"

#include <QPainter>
#include <QPen>

#include <algorithm>
#include <cmath>

ArcPedalItem::ArcPedalItem(QQuickItem *parent) : QQuickPaintedItem(parent) {
  setAntialiasing(true);
  setOpaquePainting(false);
}

void ArcPedalItem::setPosition(double position) {
  const double clamped = std::clamp(position, 0.0, 1.0);
  if (qFuzzyCompare(m_position + 1.0, clamped + 1.0)) {
    return;
  }
  m_position = clamped;
  emit valueChanged();
  update();
}

void ArcPedalItem::setStartAngle(double angle) {
  if (qFuzzyCompare(m_startAngle + 1.0, angle + 1.0)) {
    return;
  }
  m_startAngle = angle;
  emit geometryChanged();
  update();
}

void ArcPedalItem::setSpanAngle(double angle) {
  if (qFuzzyCompare(m_spanAngle + 1.0, angle + 1.0)) {
    return;
  }
  m_spanAngle = angle;
  emit geometryChanged();
  update();
}

void ArcPedalItem::setStrokeWidth(double width) {
  const double clamped = std::max(0.0, width);
  if (qFuzzyCompare(m_strokeWidth + 1.0, clamped + 1.0)) {
    return;
  }
  m_strokeWidth = clamped;
  emit geometryChanged();
  update();
}

void ArcPedalItem::setBackgroundColor(const QColor &color) {
  if (m_backgroundColor == color) {
    return;
  }
  m_backgroundColor = color;
  emit colorsChanged();
  update();
}

void ArcPedalItem::setIndicatorColor(const QColor &color) {
  if (m_indicatorColor == color) {
    return;
  }
  m_indicatorColor = color;
  emit colorsChanged();
  update();
}

void ArcPedalItem::paint(QPainter *painter) {
  const QRectF bounds = boundingRect();
  const double size = std::min(bounds.width(), bounds.height());
  if (size < 16.0 || std::abs(m_spanAngle) < 0.1) {
    return;
  }

  painter->save();
  painter->setRenderHint(QPainter::Antialiasing, true);

  const double stroke =
      m_strokeWidth > 0.0 ? m_strokeWidth : std::clamp(size * 0.075, 4.0, 14.0);
  const double half = stroke * 0.5 + 1.0;
  const QPointF center = bounds.center();
  const double radius = size * 0.5 - half;
  const QRectF arcRect(center.x() - radius, center.y() - radius, radius * 2.0,
                       radius * 2.0);

  painter->setBrush(Qt::NoBrush);

  // Track background arc
  painter->setPen(QPen(m_backgroundColor, stroke, Qt::SolidLine, Qt::RoundCap,
                       Qt::RoundJoin));
  painter->drawArc(arcRect, static_cast<int>(std::lround(m_startAngle * 16.0)),
                   static_cast<int>(std::lround(m_spanAngle * 16.0)));

  // Active filled arc
  if (m_position > 0.002) {
    painter->setPen(QPen(m_indicatorColor, stroke, Qt::SolidLine, Qt::RoundCap,
                         Qt::RoundJoin));
    painter->drawArc(
        arcRect, static_cast<int>(std::lround(m_startAngle * 16.0)),
        static_cast<int>(std::lround(m_spanAngle * m_position * 16.0)));
  }

  painter->restore();
}
