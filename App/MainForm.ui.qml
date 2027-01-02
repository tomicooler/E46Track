import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.tomicooler.e46track 1.0

Page {
    property alias startTimeLabel: startTimeLabel
    property alias elapsedTimeLabel: elapsedTimeLabel
    property alias recordingSwitch: recordingSwitch
    property alias chartToggle: chartToggle
    property alias horizontalToggle: horizontalToggle
    property alias latencyLabel: latencyLabel
    property alias dashboard: dashboard
    width: 640
    height: 480
    title: qsTr("E46Track")

    ColumnLayout {
        anchors.fill: parent

        RowLayout {
            Layout.margins: 10
            spacing: 10

            Item {
                Layout.fillWidth: true
            }

            Label {
                id: startTimeLabel
            }

            Label {
                id: elapsedTimeLabel
            }

            Switch {
                id: recordingSwitch
                text: qsTr("Recording")
            }

            CheckBox {
                id: chartToggle
                text: qsTr("Chart")
                checked: true
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Show rolling Speed / Throttle / Brake chart")
            }

            CheckBox {
                id: horizontalToggle
                text: qsTr("Horizontal")
                checked: false
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Place live chart on the left of the gauges (horizontal) instead of above (vertical)")
            }

            Item {
                Layout.fillWidth: true
            }
        }

        RowLayout {
            Item {
                Layout.fillWidth: true
            }

            Label {
                id: latencyLabel
            }

            Item {
                Layout.fillWidth: true
            }
        }

        Dashboard {
            id: dashboard
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }
}
