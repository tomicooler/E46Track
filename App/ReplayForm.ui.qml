import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Controls.Material
import com.tomicooler.e46track 1.0

Page {
    id: page

    property bool exporting: false
    property alias timestampLabel: timestampLabel
    property alias openButton: openButton
    property alias exportButton: exportButton
    property alias shareButton: shareButton
    property alias exportRangeSlider: exportRangeSlider
    property alias exportRangeRow: exportRangeRow
    property alias setStartButton: setStartButton
    property alias setEndButton: setEndButton
    property alias exportRangeLabel: exportRangeLabel
    property alias resetRangeButton: resetRangeButton
    property alias exportProgressRow: exportProgressRow
    property alias exportProgressBar: exportProgressBar
    property alias exportProgressLabel: exportProgressLabel
    property alias prevButton: prevButton
    property alias playPauseButton: playPauseButton
    property alias nextButton: nextButton
    property alias dashboard: dashboard
    property alias dashWidth: dashWidth
    property alias chartToggle: chartToggle
    property alias horizontalToggle: horizontalToggle
    property alias slider: slider
    property alias position: position
    property alias size: sizeLabel

    width: 640
    height: 480
    title: qsTr("Replay")

    ColumnLayout {
        id: layout
        anchors.left: parent.left
        anchors.right: parent.right

        RowLayout {
            Layout.margins: 10
            spacing: 10

            Item {
                Layout.fillWidth: true
            }

            Label {
                id: timestampLabel
            }

            Item {
                Layout.fillWidth: true
            }
        }

        Slider {
            id: slider
            Layout.leftMargin: 5
            Layout.rightMargin: 5
            Layout.fillWidth: true
            from: 0
            stepSize: 1
            hoverEnabled: true
            enabled: !page.exporting
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Scrub through interpolated 30 fps replay frames")
        }

        RowLayout {
            Label {
                id: position
                Layout.leftMargin: 5
            }

            Item {
                Layout.fillWidth: true
            }

            Label {
                id: sizeLabel
                Layout.rightMargin: 5
            }
        }

        RangeSlider {
            id: exportRangeSlider
            Layout.leftMargin: 5
            Layout.rightMargin: 5
            Layout.fillWidth: true
            from: 0
            stepSize: 1
            hoverEnabled: true
            enabled: !page.exporting
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Select start and end frames for export")
        }

        RowLayout {
            id: exportRangeRow
            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            spacing: 8

            Item {
                Layout.fillWidth: true
            }

            Button {
                id: setStartButton
                text: qsTr("Set Start")
                flat: true
                enabled: !page.exporting
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Set export start frame to current position")
            }

            Button {
                id: setEndButton
                text: qsTr("Set End")
                flat: true
                enabled: !page.exporting
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Set export end frame to current position")
            }

            Label {
                id: exportRangeLabel
            }

            Button {
                id: resetRangeButton
                text: qsTr("Reset")
                flat: true
                enabled: !page.exporting
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Reset export range to full recording")
            }

            Item {
                Layout.fillWidth: true
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Item {
                Layout.fillWidth: true
            }

            Label {
                text: qsTr("Overlay Width:")
            }

            TextField {
                id: dashWidth
                Layout.preferredWidth: 76
                Layout.maximumWidth: 90
                text: qsTr("400")
                selectByMouse: true
                enabled: !page.exporting
                inputMethodHints: Qt.ImhDigitsOnly
                hoverEnabled: true
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Exported overlay width in pixels (currently %1 × %2 px). Height adjusts automatically to match vertical/horizontal layout.").arg(Math.round(dashboard.width)).arg(Math.round(dashboard.height))
            }

            Label {
                text: qsTr("px")
            }

            CheckBox {
                id: chartToggle
                text: qsTr("Chart")
                checked: true
                enabled: !page.exporting
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Include the rolling Speed / Throttle / Brake chart in replay and exported PNG frames")
            }

            CheckBox {
                id: horizontalToggle
                text: qsTr("Horizontal")
                checked: false
                enabled: chartToggle.checked && !page.exporting
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Place the live chart on the left of the gauges (horizontal) instead of above (vertical)")
            }

            Item {
                Layout.fillWidth: true
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Item {
                Layout.fillWidth: true
            }

            ToolButton {
                id: openButton
                icon.name: qsTr("Open")
                icon.source: "qrc:/icons/folder_open-black-48dp.svg"
                enabled: !page.exporting && !playPauseButton.checked
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Open a telemetry CSV file")
            }

            ToolButton {
                id: prevButton
                icon.name: qsTr("Previous")
                icon.source: "qrc:/icons/skip_previous-black-48dp.svg"
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Step one frame backward")
            }

            ToolButton {
                id: playPauseButton
                icon.name: checked ? qsTr("Pause") : qsTr("Play")
                icon.source: checked ? "qrc:/icons/pause-black-48dp.svg" : "qrc:/icons/play_arrow-black-48dp.svg"
                checkable: true
                ToolTip.visible: hovered
                ToolTip.text: checked ? qsTr("Pause replay") : qsTr("Play telemetry replay at 30 fps")
            }

            ToolButton {
                id: nextButton
                icon.name: qsTr("Next")
                icon.source: "qrc:/icons/skip_next-black-48dp.svg"
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Step one frame forward")
            }

            ToolButton {
                id: exportButton
                icon.name: page.exporting ? qsTr("Cancel Export") : qsTr("Export")
                icon.source: page.exporting ? "qrc:/icons/stop-black-48dp.svg" : "qrc:/icons/get_app-black-48dp.svg"
                ToolTip.visible: hovered
            }

            ToolButton {
                id: shareButton
                icon.name: qsTr("Share")
                icon.source: "qrc:/icons/share-black-48dp.svg"
                visible: false
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Share exported ZIP archive")
            }

            Item {
                Layout.fillWidth: true
            }
        }

        RowLayout {
            id: exportProgressRow
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.bottomMargin: 4
            spacing: 10
            visible: page.exporting

            ProgressBar {
                id: exportProgressBar
                Layout.fillWidth: true
                from: 0.0
                to: 1.0
                value: 0.0
            }

            Label {
                id: exportProgressLabel
            }
        }
    }

    Flickable {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: layout.bottom
        anchors.bottom: parent.bottom
        width: Math.min(parent.width, dashboard.width)
        contentWidth: dashboard.width
        contentHeight: dashboard.height
        clip: true
        Dashboard {
            id: dashboard
            width: 400
            height: width
            color: Material.backgroundColor
        }
    }
}
