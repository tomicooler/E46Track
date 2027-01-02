#ifndef DASHBOARDITEM_H
#define DASHBOARDITEM_H

#include <QColor>
#include <QPointer>
#include <QQuickPaintedItem>

#include "model.h"
#include "telemetryhistory.h"

// Live & Replay QML Dashboard item backed directly by DashboardRenderer so the
// on-screen HUD and offscreen video/ZIP export share a single QPainter path.
class DashboardItem : public QQuickPaintedItem {
  Q_OBJECT

  Q_PROPERTY(Model *model READ model WRITE setModel NOTIFY modelChanged)
  Q_PROPERTY(TelemetryHistory *history READ history WRITE setHistory NOTIFY
                 historyChanged)
  Q_PROPERTY(bool kmphDisabled READ kmphDisabled WRITE setKmphDisabled NOTIFY
                 appearanceChanged)
  Q_PROPERTY(bool hideSpeedWhenDisabled READ hideSpeedWhenDisabled WRITE
                 setHideSpeedWhenDisabled NOTIFY appearanceChanged)
  Q_PROPERTY(bool brakeVisible READ brakeVisible WRITE setBrakeVisible NOTIFY
                 appearanceChanged)
  Q_PROPERTY(bool yawVisible READ yawVisible WRITE setYawVisible NOTIFY
                 appearanceChanged)
  Q_PROPERTY(bool latgVisible READ latgVisible WRITE setLatgVisible NOTIFY
                 appearanceChanged)
  Q_PROPERTY(bool slipAngleVisible READ slipAngleVisible WRITE
                 setSlipAngleVisible NOTIFY appearanceChanged)
  Q_PROPERTY(bool chartVisible READ chartVisible WRITE setChartVisible NOTIFY
                 appearanceChanged)
  Q_PROPERTY(bool horizontalLayout READ horizontalLayout WRITE
                 setHorizontalLayout NOTIFY appearanceChanged)
  Q_PROPERTY(qint64 elapsed READ elapsed WRITE setElapsed NOTIFY elapsedChanged)
  Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY appearanceChanged)

public:
  explicit DashboardItem(QQuickItem *parent = nullptr);

  Model *model() const;
  void setModel(Model *model);

  TelemetryHistory *history() const;
  void setHistory(TelemetryHistory *history);

  bool kmphDisabled() const { return m_kmphDisabled; }
  void setKmphDisabled(bool disabled);

  bool hideSpeedWhenDisabled() const { return m_hideSpeedWhenDisabled; }
  void setHideSpeedWhenDisabled(bool hide);

  bool brakeVisible() const { return m_brakeVisible; }
  void setBrakeVisible(bool visible);

  bool yawVisible() const { return m_yawVisible; }
  void setYawVisible(bool visible);

  bool latgVisible() const { return m_latgVisible; }
  void setLatgVisible(bool visible);

  bool slipAngleVisible() const { return m_slipAngleVisible; }
  void setSlipAngleVisible(bool visible);

  bool chartVisible() const { return m_chartVisible; }
  void setChartVisible(bool visible);

  bool horizontalLayout() const { return m_horizontalLayout; }
  void setHorizontalLayout(bool horizontal);

  qint64 elapsed() const { return m_elapsed; }
  void setElapsed(qint64 elapsed);

  QColor color() const { return fillColor(); }
  void setColor(const QColor &color);

  void paint(QPainter *painter) override;

signals:
  void modelChanged();
  void historyChanged();
  void appearanceChanged();
  void elapsedChanged();

private:
  QPointer<Model> m_model;
  QPointer<TelemetryHistory> m_history;
  bool m_kmphDisabled{false};
  bool m_hideSpeedWhenDisabled{false};
  bool m_brakeVisible{true};
  bool m_yawVisible{true};
  bool m_latgVisible{true};
  bool m_slipAngleVisible{true};
  bool m_chartVisible{true};
  bool m_horizontalLayout{false};
  qint64 m_elapsed{0};
};

#endif // DASHBOARDITEM_H
