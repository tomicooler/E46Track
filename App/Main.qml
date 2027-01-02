import QtQuick
import com.tomicooler.e46track 1.0

MainForm {
    property Model model
    property TelemetryHistory history
    property DataLogger logger
    property int latencyMs
    property bool kmphDisabled
    property bool hasBrake: true
    property bool hasYaw: true
    property bool hasLatg: true
    property bool isAndroid: false
    property bool showTelemetryChart: true
    property bool horizontalChartLayout: false

    startTimeLabel.text: new Date(logger.startTime).toLocaleString(Qt.locale(), "MM-dd hh:mm:ss")
    elapsedTimeLabel.text: new Date(logger.elapsedTime).toLocaleString(Qt.locale(), "mm:ss")
    latencyLabel.text: qsTr("Latency: %1 ms").arg(latencyMs)
    recordingSwitch.checked: logger.logging
    recordingSwitch.onToggled: {
        logger.logging = recordingSwitch.checked;
    }

    Connections {
        target: logger
        function onLoggingChanged() {
            recordingSwitch.checked = logger.logging;
        }
    }
    chartToggle.checked: showTelemetryChart
    chartToggle.onToggled: {
        showTelemetryChart = chartToggle.checked;
    }
    horizontalToggle.visible: !isAndroid
    horizontalToggle.enabled: showTelemetryChart
    horizontalToggle.checked: horizontalChartLayout
    horizontalToggle.onToggled: {
        horizontalChartLayout = horizontalToggle.checked;
    }

    dashboard.model: model
    dashboard.history: history
    dashboard.kmphDisabled: kmphDisabled
    dashboard.brakeVisible: hasBrake
    dashboard.yawVisible: hasYaw
    dashboard.latgVisible: hasLatg
    dashboard.slipAngleVisible: hasYaw
    dashboard.chartVisible: showTelemetryChart
    dashboard.horizontalLayout: isAndroid ? (width > height) : horizontalChartLayout
    dashboard.elapsed: logger.elapsedTime
}
