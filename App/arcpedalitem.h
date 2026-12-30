#ifndef ARCPEDALITEM_H
#define ARCPEDALITEM_H

#include <QColor>
#include <QQuickPaintedItem>

// Curved half-circle pedal indicator (Brake on left, Throttle on right)
// rendered synchronously via QPainter so live updates and 30 fps Replay video
// exports stay crisp and frame-accurate.
class ArcPedalItem : public QQuickPaintedItem {
  Q_OBJECT

  Q_PROPERTY(double position READ position WRITE setPosition NOTIFY valueChanged)
  Q_PROPERTY(double startAngle READ startAngle WRITE setStartAngle NOTIFY
                 geometryChanged)
  Q_PROPERTY(
      double spanAngle READ spanAngle WRITE setSpanAngle NOTIFY geometryChanged)
  Q_PROPERTY(double strokeWidth READ strokeWidth WRITE setStrokeWidth NOTIFY
                 geometryChanged)
  Q_PROPERTY(QColor backgroundColor READ backgroundColor WRITE
                 setBackgroundColor NOTIFY colorsChanged)
  Q_PROPERTY(QColor indicatorColor READ indicatorColor WRITE setIndicatorColor
                 NOTIFY colorsChanged)

public:
  explicit ArcPedalItem(QQuickItem *parent = nullptr);

  double position() const { return m_position; }
  double startAngle() const { return m_startAngle; }
  double spanAngle() const { return m_spanAngle; }
  double strokeWidth() const { return m_strokeWidth; }
  QColor backgroundColor() const { return m_backgroundColor; }
  QColor indicatorColor() const { return m_indicatorColor; }

  void setPosition(double position);
  void setStartAngle(double angle);
  void setSpanAngle(double angle);
  void setStrokeWidth(double width);
  void setBackgroundColor(const QColor &color);
  void setIndicatorColor(const QColor &color);

  void paint(QPainter *painter) override;

  static void paintArc(QPainter *painter, const QRectF &bounds, double position,
                       double startAngle, double spanAngle, double strokeWidth,
                       const QColor &backgroundColor,
                       const QColor &indicatorColor);

signals:
  void valueChanged();
  void geometryChanged();
  void colorsChanged();

private:
  double m_position{0.0};
  double m_startAngle{250.0}; // Qt deg (0 = 3 o'clock, CCW positive)
  double m_spanAngle{-140.0}; // Negative = clockwise upward on left side
  double m_strokeWidth{0.0};  // 0 = auto-scale with item size
  QColor m_backgroundColor{QColor(56, 61, 71, 218)};
  QColor m_indicatorColor{QStringLiteral("#FF3B47")};
};

#endif // ARCPEDALITEM_H
