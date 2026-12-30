#include "dashboarditem.h"

#include "dashboardrenderer.h"

#include <QGuiApplication>
#include <QPainter>

#include <cmath>

DashboardItem::DashboardItem(QQuickItem *parent) : QQuickPaintedItem(parent) {
  setAntialiasing(true);
  setOpaquePainting(false);
  setFillColor(Qt::transparent);
}

Model *DashboardItem::model() const { return m_model.data(); }

void DashboardItem::setModel(Model *model) {
  if (m_model == model) {
    return;
  }
  if (m_model) {
    disconnect(m_model, nullptr, this, nullptr);
  }
  m_model = model;
  if (m_model) {
    auto scheduleRepaint = [this]() { update(); };
    connect(m_model, &Model::speedChanged, this, scheduleRepaint);
    connect(m_model, &Model::brakeChanged, this, scheduleRepaint);
    connect(m_model, &Model::steeringAngleChanged, this, scheduleRepaint);
    connect(m_model, &Model::throttleChanged, this, scheduleRepaint);
    connect(m_model, &Model::rpmChanged, this, scheduleRepaint);
    connect(m_model, &Model::yawChanged, this, scheduleRepaint);
    connect(m_model, &Model::latgChanged, this, scheduleRepaint);
    connect(m_model, &Model::slipAngleChanged, this, scheduleRepaint);
    connect(m_model, &Model::steeringRatioChanged, this, scheduleRepaint);
    connect(m_model, &Model::updated, this, scheduleRepaint);
  }
  emit modelChanged();
  update();
}

TelemetryHistory *DashboardItem::history() const { return m_history.data(); }

void DashboardItem::setHistory(TelemetryHistory *history) {
  if (m_history == history) {
    return;
  }
  if (m_history) {
    disconnect(m_history, nullptr, this, nullptr);
  }
  m_history = history;
  if (m_history) {
    auto scheduleRepaint = [this]() { update(); };
    connect(m_history, &TelemetryHistory::historyChanged, this,
            scheduleRepaint);
    connect(m_history, &TelemetryHistory::windowSecondsChanged, this,
            scheduleRepaint);
  }
  emit historyChanged();
  update();
}

void DashboardItem::setKmphDisabled(bool disabled) {
  if (m_kmphDisabled == disabled) {
    return;
  }
  m_kmphDisabled = disabled;
  emit appearanceChanged();
  update();
}

void DashboardItem::setHideSpeedWhenDisabled(bool hide) {
  if (m_hideSpeedWhenDisabled == hide) {
    return;
  }
  m_hideSpeedWhenDisabled = hide;
  emit appearanceChanged();
  update();
}

void DashboardItem::setBrakeVisible(bool visible) {
  if (m_brakeVisible == visible) {
    return;
  }
  m_brakeVisible = visible;
  emit appearanceChanged();
  update();
}

void DashboardItem::setYawVisible(bool visible) {
  if (m_yawVisible == visible) {
    return;
  }
  m_yawVisible = visible;
  emit appearanceChanged();
  update();
}

void DashboardItem::setLatgVisible(bool visible) {
  if (m_latgVisible == visible) {
    return;
  }
  m_latgVisible = visible;
  emit appearanceChanged();
  update();
}

void DashboardItem::setSlipAngleVisible(bool visible) {
  if (m_slipAngleVisible == visible) {
    return;
  }
  m_slipAngleVisible = visible;
  emit appearanceChanged();
  update();
}

void DashboardItem::setChartVisible(bool visible) {
  if (m_chartVisible == visible) {
    return;
  }
  m_chartVisible = visible;
  emit appearanceChanged();
  update();
}

void DashboardItem::setHorizontalLayout(bool horizontal) {
  if (m_horizontalLayout == horizontal) {
    return;
  }
  m_horizontalLayout = horizontal;
  emit appearanceChanged();
  update();
}

void DashboardItem::setElapsed(qint64 elapsed) {
  if (m_elapsed == elapsed) {
    return;
  }
  m_elapsed = elapsed;
  emit elapsedChanged();
  if (!m_chartVisible && m_kmphDisabled && !m_hideSpeedWhenDisabled) {
    update();
  }
}

void DashboardItem::setColor(const QColor &color) {
  if (fillColor() == color) {
    return;
  }
  setFillColor(color);
  emit appearanceChanged();
  update();
}

void DashboardItem::paint(QPainter *painter) {
  const int w = static_cast<int>(std::lround(width()));
  const int h = static_cast<int>(std::lround(height()));
  if (w < 64 || h < 64) {
    return;
  }

  DashboardRenderer::Config cfg;
  cfg.width = w;
  cfg.height = h;
  cfg.chartVisible = m_chartVisible;
  cfg.horizontalLayout = m_horizontalLayout;
  cfg.hasSpeed = !m_kmphDisabled;
  cfg.hideSpeedWhenDisabled = m_hideSpeedWhenDisabled;
  cfg.hasBrake = m_brakeVisible;
  cfg.hasYaw = m_yawVisible;
  cfg.hasLatg = m_latgVisible;
  cfg.slipAngleVisible = m_slipAngleVisible;
  cfg.elapsedMs = m_elapsed;
  cfg.steeringRatio =
      m_model ? m_model->steeringRatio() : SlipAngle::kDefaultSteeringRatio;
  cfg.chartWindowSeconds =
      m_history ? m_history->windowSeconds()
                : TelemetryHistory::kDefaultWindowSeconds;
  cfg.baseFont = QGuiApplication::font();

  const Model::Data data = m_model ? m_model->data() : Model::Data{};
  const QList<TelemetrySample> emptySamples;
  const QList<TelemetrySample> &samples =
      m_history ? m_history->samples() : emptySamples;

  DashboardRenderer::paint(painter, cfg, data, samples);
}
