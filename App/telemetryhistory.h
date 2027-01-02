#ifndef TELEMETRYHISTORY_H
#define TELEMETRYHISTORY_H

#include <QList>
#include <QObject>
#include <QtGlobal>

#include <algorithm>

#include "model.h"

struct TelemetrySample {
  qint64 timestampMs{0};
  double speedKmh{0.0};
  double throttlePct{0.0}; // 0..100 %
  double brakeBar{0.0};    // bar (clamped >= 0 for display)
};

// Rolling time-window buffer feeding TelemetryChartItem in both Live driving
// mode (append on each Model::updated()) and Replay / video-export mode
// (exact timestamp-window slicing from ReplayModel's sequence on any seek).
class TelemetryHistory : public QObject {
  Q_OBJECT

  Q_PROPERTY(int windowSeconds READ windowSeconds WRITE setWindowSeconds NOTIFY
                 windowSecondsChanged)

public:
  static constexpr int kDefaultWindowSeconds = 10;
  static constexpr int kMinWindowSeconds = 5;
  static constexpr int kMaxWindowSeconds = 60;
  static constexpr double kThrottleMinVolts = 0.75;
  static constexpr double kThrottleMaxVolts = 3.94;
  static constexpr int kMaxSamples = 6400; // > 60 s at 100 Hz

  explicit TelemetryHistory(QObject *parent = nullptr) : QObject(parent) {}

  int windowSeconds() const { return m_windowSeconds; }
  qint64 windowMs() const {
    return static_cast<qint64>(m_windowSeconds) * 1000;
  }

  void setWindowSeconds(int seconds) {
    seconds = std::clamp(seconds, kMinWindowSeconds, kMaxWindowSeconds);
    if (m_windowSeconds == seconds) {
      return;
    }
    m_windowSeconds = seconds;
    pruneToWindow();
    emit windowSecondsChanged(m_windowSeconds);
    emit historyChanged();
  }

  static double throttleVoltsToPercent(double volts) {
    const double pct = (volts - kThrottleMinVolts) /
                       (kThrottleMaxVolts - kThrottleMinVolts) * 100.0;
    return std::clamp(pct, 0.0, 100.0);
  }

  void clear() {
    if (m_samples.isEmpty()) {
      return;
    }
    m_samples.clear();
    emit historyChanged();
  }

  void append(qint64 timestampMs, double speedKmh, double throttleVolts,
              double brakeBar) {
    if (!m_samples.isEmpty() && timestampMs < m_samples.last().timestampMs) {
      m_samples.clear();
    }

    TelemetrySample sample;
    sample.timestampMs = timestampMs;
    sample.speedKmh = std::max(0.0, speedKmh);
    sample.throttlePct = throttleVoltsToPercent(throttleVolts);
    sample.brakeBar = std::max(0.0, brakeBar);

    if (!m_samples.isEmpty() && m_samples.last().timestampMs == timestampMs) {
      m_samples.last() = sample;
    } else {
      m_samples.append(sample);
    }

    pruneToWindow();
    emit historyChanged();
  }

  void setWindowFromSequence(const QList<Model::Data> &sequence,
                             int currentIndex) {
    m_samples.clear();
    if (sequence.isEmpty() || currentIndex < 0 ||
        currentIndex >= sequence.size()) {
      emit historyChanged();
      return;
    }

    const qint64 endTs = sequence.at(currentIndex).timestamp;
    const qint64 cutoffTs = endTs - windowMs();

    // Walk backward to find the first index inside [cutoffTs, endTs], keeping
    // one anchor sample immediately before cutoffTs (if present) so traces
    // extend cleanly to the left border of the chart.
    int startIdx = currentIndex;
    while (startIdx > 0 && sequence.at(startIdx).timestamp > cutoffTs) {
      --startIdx;
    }

    const int count = currentIndex - startIdx + 1;
    m_samples.reserve(count);
    for (int i = startIdx; i <= currentIndex; ++i) {
      const Model::Data &d = sequence.at(i);
      TelemetrySample s;
      s.timestampMs = d.timestamp;
      s.speedKmh = std::max(0.0, d.speed);
      s.throttlePct = throttleVoltsToPercent(d.throttle);
      s.brakeBar = std::max(0.0, d.brake);
      m_samples.append(s);
    }

    emit historyChanged();
  }

  const QList<TelemetrySample> &samples() const { return m_samples; }

  qint64 endTimestampMs() const {
    return m_samples.isEmpty() ? 0 : m_samples.last().timestampMs;
  }

signals:
  void windowSecondsChanged(int seconds);
  void historyChanged();

private:
  void pruneToWindow() {
    if (m_samples.size() <= 1) {
      return;
    }
    const qint64 cutoffTs = m_samples.last().timestampMs - windowMs();
    int dropCount = 0;
    // Keep one anchor sample at or before cutoffTs when available.
    while (dropCount + 1 < m_samples.size() &&
           m_samples.at(dropCount + 1).timestampMs <= cutoffTs) {
      ++dropCount;
    }
    if (m_samples.size() - dropCount > kMaxSamples) {
      dropCount = m_samples.size() - kMaxSamples;
    }
    if (dropCount > 0) {
      m_samples.remove(0, dropCount);
    }
  }

  QList<TelemetrySample> m_samples;
  int m_windowSeconds{kDefaultWindowSeconds};
};

#endif // TELEMETRYHISTORY_H
