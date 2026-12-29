import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Controls.Material

Page {
    id: page

    property alias timestampLabel: timestampLabel
    property alias exportButton: exportButton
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
            enabled: !exportButton.checked
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Scrub through interpolated 60 fps replay frames")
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
                enabled: !exportButton.checked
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
                enabled: !exportButton.checked
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Include the rolling Speed / Throttle / Brake chart in replay and exported PNG frames")
            }

            CheckBox {
                id: horizontalToggle
                text: qsTr("Horizontal")
                checked: false
                enabled: chartToggle.checked && !exportButton.checked
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Place the live chart on the left of the gauges (horizontal) instead of above (vertical)")
            }

            ToolButton {
                id: exportButton
                icon.name: qsTr("Export")
                icon.source: "qrc:/icons/get_app-black-48dp.svg"
                checkable: true
                enabled: !playPauseButton.checked
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Export transparent 60 fps PNG frame sequence + input.txt / ffmpeg.sh to Downloads")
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
                ToolTip.text: checked ? qsTr("Pause replay") : qsTr("Play telemetry replay at 60 fps")
            }

            ToolButton {
                id: nextButton
                icon.name: qsTr("Next")
                icon.source: "qrc:/icons/skip_next-black-48dp.svg"
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Step one frame forward")
            }

            Item {
                Layout.fillWidth: true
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
            color: exportButton.checked ? "transparent" : Material.backgroundColor
        }
    }
}
