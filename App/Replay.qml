import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import com.tomicooler.e46track 1.0

ReplayForm {
    property double steeringRatio: 15.4
    property bool isAndroid: false
    property bool showTelemetryChart: true
    property bool horizontalChartLayout: false
    property int chartWindowSeconds: 10
    readonly property bool useHorizontalLayout: isAndroid ? (width > height) : horizontalToggle.checked

    function formatDuration(ms) {
        let totalSec = Math.max(0, Math.round(ms / 1000));
        let minutes = Math.floor(totalSec / 60);
        let seconds = totalSec % 60;
        return "%1:%2".arg(minutes).arg(String(seconds).padStart(2, '0'));
    }

    exporting: replaymodel.exporting
    exportWidth: Math.max(200, Number(dashWidth.text) || 400)
    exportHeight: !chartToggle.checked
        ? exportWidth
        : (useHorizontalLayout ? Math.round(exportWidth * 0.50) : Math.round(exportWidth * 1.18))

    onCompactLandscapeChanged: {
        pageFlickable.contentY = 0;
        controlsFlickable.contentY = 0;
    }

    onSteeringRatioChanged: {
        replaymodel.model.setSteeringRatio(steeringRatio);
    }

    onChartWindowSecondsChanged: {
        replaymodel.setChartWindowSeconds(chartWindowSeconds);
    }

    Component.onCompleted: {
        chartToggle.checked = showTelemetryChart;
        horizontalToggle.checked = horizontalChartLayout;
    }

    Component.onDestruction: {
        if (replaymodel.exporting) {
            replaymodel.cancelExport();
        }
    }

    horizontalToggle.visible: !isAndroid
    horizontalToggle.onToggled: {
        horizontalChartLayout = horizontalToggle.checked;
    }

    InfoDialog {
        id: info
        anchors.fill: parent
    }

    Dialog {
        id: exportDoneDialog
        property string exportedPath: ""
        property bool canShare: false

        title: qsTr("Export complete")
        modal: true
        width: Math.min(parent.width * 0.85, 420)
        x: (parent.width - width) / 2
        y: (parent.height - height) / 2

        ColumnLayout {
            anchors.fill: parent
            spacing: 12

            Label {
                Layout.fillWidth: true
                wrapMode: Label.Wrap
                text: exportDoneDialog.canShare
                    ? qsTr("Saved uncompressed ZIP archive to:\n%1").arg(exportDoneDialog.exportedPath)
                    : (exportDoneDialog.exportedPath.endsWith(".webm")
                        ? qsTr("Exported transparent WebM video to:\n%1").arg(exportDoneDialog.exportedPath)
                        : qsTr("Exported frames to:\n%1").arg(exportDoneDialog.exportedPath))
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Item {
                    Layout.fillWidth: true
                }

                Button {
                    text: qsTr("Share")
                    visible: exportDoneDialog.canShare
                    highlighted: true
                    onClicked: {
                        replaymodel.shareLastExport();
                        exportDoneDialog.close();
                    }
                }

                Button {
                    text: qsTr("Close")
                    onClicked: exportDoneDialog.close()
                }
            }
        }
    }

    FileDialog {
        id: dialog
        title: qsTr("Please choose a CSV file")
        currentFolder: replaymodel.directory()
        // On Android, strict *.csv MIME filtering ("text/csv") greys out CSV
        // files tagged by Downloads/MediaStore as text/comma-separated-values,
        // text/plain, or application/octet-stream.
        nameFilters: (isAndroid || Qt.platform.os === "android")
            ? [qsTr("All files (*)")]
            : [qsTr("CSV files (*.csv)"), qsTr("All files (*)")]

        onAccepted: {
            replaymodel.loadUrl(dialog.selectedFile);
        }
    }

    ReplayModel {
        id: replaymodel

        Component.onCompleted: {
            replaymodel.model.setSteeringRatio(steeringRatio);
            replaymodel.setChartWindowSeconds(chartWindowSeconds);
        }

        onExportFinished: function(exportedPath, canShare) {
            exportDoneDialog.exportedPath = exportedPath;
            exportDoneDialog.canShare = canShare;
            exportDoneDialog.open();
        }

        onIndexChanged: {
            if (replaymodel.index >= (replaymodel.size - 1)) {
                playPauseButton.checked = false;
            }

            slider.value = replaymodel.index;
        }

        onExportRangeChanged: {
            exportRangeSlider.setValues(replaymodel.exportStartIndex, replaymodel.exportEndIndex);
        }

        onError: function(message) {
            info.displayDialog(qsTr("error"), message);
        }
    }

    slider.to: Math.max(0, replaymodel.size - 1)
    slider.onMoved: replaymodel.index = slider.value
    position.text: replaymodel.size > 0 ? (replaymodel.index + 1) : 0
    size.text: replaymodel.size

    exportRangeSlider.visible: replaymodel.size > 1
    exportRangeSlider.to: Math.max(0, replaymodel.size - 1)
    exportRangeSlider.first.onMoved: {
        let idx = Math.round(exportRangeSlider.first.value);
        replaymodel.exportStartIndex = idx;
        replaymodel.index = idx;
    }
    exportRangeSlider.second.onMoved: {
        let idx = Math.round(exportRangeSlider.second.value);
        replaymodel.exportEndIndex = idx;
        replaymodel.index = idx;
    }

    exportRangeRow.visible: replaymodel.size > 1
    setStartButton.onClicked: replaymodel.exportStartIndex = replaymodel.index
    setEndButton.onClicked: replaymodel.exportEndIndex = replaymodel.index
    resetRangeButton.enabled: !replaymodel.exporting
        && (replaymodel.exportStartIndex > 0 || replaymodel.exportEndIndex < (replaymodel.size - 1))
    resetRangeButton.onClicked: replaymodel.resetExportRange()
    exportRangeLabel.text: replaymodel.size > 0
        ? qsTr("%1–%2 (%3)")
            .arg(replaymodel.exportStartIndex + 1)
            .arg(replaymodel.exportEndIndex + 1)
            .arg(formatDuration(replaymodel.exportRangeDurationMs))
        : ""

    timestampLabel.text: replaymodel.size > 0
        ? new Date(replaymodel.model.timestamp).toLocaleString(Qt.locale(), "MM-dd hh:mm:ss")
        : qsTr("Open a CSV file to replay")

    openButton.onClicked: dialog.open()
    prevButton.onClicked: replaymodel.prev()
    prevButton.enabled: replaymodel.index >= 1 && !replaymodel.exporting
    playPauseButton.onClicked: replaymodel.playPause()
    playPauseButton.enabled: nextButton.enabled
    nextButton.onClicked: replaymodel.next()
    nextButton.enabled: replaymodel.index < (replaymodel.size - 1) && !replaymodel.exporting

    exportButton.enabled: replaymodel.size > 0 && !playPauseButton.checked
    exportButton.ToolTip.text: replaymodel.exporting
        ? qsTr("Cancel export")
        : (replaymodel.bundleExportAsZip
            ? qsTr("Export selected range as 30 fps transparent PNGs + input.txt / ffmpeg.sh (WebM) in an uncompressed ZIP in Downloads/E46Track")
            : (replaymodel.ffmpegAvailable
                ? qsTr("Export selected range directly to a transparent 30 fps WebM video in Downloads via ffmpeg")
                : qsTr("Export selected range as 30 fps transparent PNGs + input.txt / ffmpeg.sh (WebM) to Downloads")))
    exportButton.onClicked: {
        if (replaymodel.exporting) {
            replaymodel.cancelExport();
        } else {
            replaymodel.startExport(
                exportWidth,
                exportHeight,
                chartToggle.checked,
                useHorizontalLayout);
        }
    }

    shareButton.visible: replaymodel.canShareExport && !replaymodel.exporting
    shareButton.onClicked: replaymodel.shareLastExport()

    exportProgressBar.value: replaymodel.exportProgress
    exportProgressLabel.text: replaymodel.exportStatusText

    dashboard.kmphDisabled: !replaymodel.hasSpeed
    dashboard.hideSpeedWhenDisabled: replaymodel.exporting
    dashboard.brakeVisible: replaymodel.hasBrake
    dashboard.yawVisible: replaymodel.hasYaw
    dashboard.latgVisible: replaymodel.hasLatg
    dashboard.slipAngleVisible: replaymodel.hasYaw
    dashboard.chartVisible: chartToggle.checked
    dashboard.horizontalLayout: useHorizontalLayout
    dashboard.history: replaymodel.history
    dashboard.model: replaymodel.model
}
