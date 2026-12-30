import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Controls.Material
import com.tomicooler.e46track 1.0

Page {
    id: page

    property bool exporting: false
    property int exportWidth: 400
    property int exportHeight: 400
    readonly property bool compactLandscape: width > height && height < 560
    property alias pageFlickable: pageFlickable
    property alias controlsFlickable: controlsFlickable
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

    Flickable {
        id: pageFlickable
        anchors.fill: parent
        clip: true
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.StopAtBounds
        interactive: !page.compactLandscape
        contentWidth: width
        contentHeight: page.compactLandscape
            ? height
            : (controlsFlickable.height + previewPane.height + 8)
        ScrollBar.vertical: ScrollBar {
            policy: (!page.compactLandscape && pageFlickable.contentHeight > pageFlickable.height)
                ? ScrollBar.AsNeeded
                : ScrollBar.AlwaysOff
        }

        Flickable {
            id: controlsFlickable
            x: 0
            y: 0
            width: page.compactLandscape
                ? Math.round(Math.min(Math.max(pageFlickable.width * 0.50, 320), pageFlickable.width * 0.58))
                : pageFlickable.width
            height: page.compactLandscape
                ? pageFlickable.height
                : layout.implicitHeight
            clip: page.compactLandscape
            flickableDirection: Flickable.VerticalFlick
            boundsBehavior: Flickable.StopAtBounds
            interactive: page.compactLandscape
            contentWidth: width
            contentHeight: layout.implicitHeight + (page.compactLandscape ? 8 : 0)
            ScrollBar.vertical: ScrollBar {
                policy: (page.compactLandscape && controlsFlickable.contentHeight > controlsFlickable.height)
                    ? ScrollBar.AsNeeded
                    : ScrollBar.AlwaysOff
            }

            ColumnLayout {
                id: layout
                width: controlsFlickable.width
                spacing: page.compactLandscape ? 2 : 4

                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 8
                    Layout.rightMargin: 8
                    Layout.topMargin: page.compactLandscape ? 4 : 8
                    spacing: 8

                    Label {
                        id: position
                        opacity: 0.8
                    }

                    Label {
                        id: timestampLabel
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                    }

                    Label {
                        id: sizeLabel
                        opacity: 0.8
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
                    Layout.leftMargin: 6
                    Layout.rightMargin: 6
                    spacing: page.compactLandscape ? 2 : 6

                    Item {
                        Layout.fillWidth: true
                        visible: !page.compactLandscape
                    }

                    Button {
                        id: setStartButton
                        text: qsTr("Set Start")
                        flat: true
                        leftPadding: 8
                        rightPadding: 8
                        topPadding: page.compactLandscape ? 4 : 8
                        bottomPadding: page.compactLandscape ? 4 : 8
                        enabled: !page.exporting
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Set export start frame to current position")
                    }

                    Button {
                        id: setEndButton
                        text: qsTr("Set End")
                        flat: true
                        leftPadding: 8
                        rightPadding: 8
                        topPadding: page.compactLandscape ? 4 : 8
                        bottomPadding: page.compactLandscape ? 4 : 8
                        enabled: !page.exporting
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Set export end frame to current position")
                    }

                    Label {
                        id: exportRangeLabel
                        Layout.fillWidth: page.compactLandscape
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideMiddle
                    }

                    Button {
                        id: resetRangeButton
                        text: qsTr("Reset")
                        flat: true
                        leftPadding: 8
                        rightPadding: 8
                        topPadding: page.compactLandscape ? 4 : 8
                        bottomPadding: page.compactLandscape ? 4 : 8
                        enabled: !page.exporting
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Reset export range to full recording")
                    }

                    Item {
                        Layout.fillWidth: true
                        visible: !page.compactLandscape
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 6
                    Layout.rightMargin: 6
                    spacing: page.compactLandscape ? 4 : 8

                    Item {
                        Layout.fillWidth: true
                    }

                    Label {
                        text: controlsFlickable.width < 420 ? qsTr("Width:") : qsTr("Overlay Width:")
                    }

                    TextField {
                        id: dashWidth
                        Layout.preferredWidth: page.compactLandscape ? 64 : 76
                        Layout.maximumWidth: 90
                        text: qsTr("400")
                        selectByMouse: true
                        enabled: !page.exporting
                        inputMethodHints: Qt.ImhDigitsOnly
                        hoverEnabled: true
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Exported overlay width in pixels (currently %1 × %2 px). Height adjusts automatically to match vertical/horizontal layout.").arg(page.exportWidth).arg(page.exportHeight)
                    }

                    Label {
                        text: qsTr("× %1 px").arg(page.exportHeight)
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
                    spacing: page.compactLandscape ? 4 : 10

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
        }

        Rectangle {
            id: paneDivider
            visible: page.compactLandscape
            x: controlsFlickable.width
            y: 8
            width: 1
            height: Math.max(0, pageFlickable.height - 16)
            color: Material.foreground
            opacity: 0.15
        }

        Item {
            id: previewPane
            x: page.compactLandscape ? (controlsFlickable.width + 1) : 0
            y: page.compactLandscape ? 0 : controlsFlickable.height
            width: page.compactLandscape
                ? Math.max(120, pageFlickable.width - controlsFlickable.width - 1)
                : pageFlickable.width
            height: page.compactLandscape
                ? pageFlickable.height
                : (dashboard.height + 16)

            readonly property real availW: Math.max(120, width - 16)
            readonly property real availH: Math.max(120, pageFlickable.height - 16)
            readonly property real previewScale: page.compactLandscape
                ? Math.min(1.0,
                           availW / Math.max(1, page.exportWidth),
                           availH / Math.max(1, page.exportHeight))
                : Math.min(1.0, availW / Math.max(1, page.exportWidth))

            Dashboard {
                id: dashboard
                anchors.centerIn: parent
                width: Math.max(64, Math.round(page.exportWidth * previewPane.previewScale))
                height: Math.max(64, Math.round(page.exportHeight * previewPane.previewScale))
                color: Material.backgroundColor
            }
        }
    }
}
