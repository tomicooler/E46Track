import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Page {
    width: 400
    height: 400
    property alias dscBrakeYawLatgFrequency: dscBrakeYawLatgFrequency
    property alias dscSteeringAngleFrequency: dscSteeringAngleFrequency
    property alias dscOffsetsFrequency: dscOffsetsFrequency
    property alias speedFrequency: speedFrequency
    property alias throttleAndRPMFrequency: throttleAndRPMFrequency
    property alias requestDelay: requestDelay
    property alias requestDelayLabel: requestDelayLabel
    property alias responseTimeout: responseTimeout
    property alias responseTimeoutLabel: responseTimeoutLabel
    title: qsTr("Configuration")

    GridLayout {
        anchors.centerIn: parent
        columnSpacing: 5
        rowSpacing: 5
        columns: 2

        Label {
            Layout.columnSpan: 2
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("The lower the more frequent. Zero -> disable.")
            font.bold: true
        }

        Label {
            text: qsTr("Throttle & RPM")
        }

        Slider {
            id: throttleAndRPMFrequency
            from: 0
            to: 50
            stepSize: 1
        }

        Label {
            text: qsTr("Speed")
        }

        Slider {
            id: speedFrequency
            from: 0
            to: 50
            stepSize: 1
        }

        Label {
            text: qsTr("DSC offsets")
        }

        Slider {
            id: dscOffsetsFrequency
            from: 0
            to: 50
            stepSize: 1
        }

        Label {
            text: qsTr("Steering Andle")
        }

        Slider {
            id: dscSteeringAngleFrequency
            from: 0
            to: 50
            stepSize: 1
        }

        Label {
            text: qsTr("Brake & Yaw & LatG")
        }

        Slider {
            id: dscBrakeYawLatgFrequency
            from: 0
            to: 50
            stepSize: 1
        }

        Label {
            id: requestDelayLabel
            text: qsTr("Request delay (ms)")
        }

        Slider {
            id: requestDelay
            from: 0
            to: 100
            stepSize: 1
        }

        Label {
            id: responseTimeoutLabel
            text: qsTr("Response timeout (ms)")
        }

        Slider {
            id: responseTimeout
            from: 100
            to: 5000
            stepSize: 50
        }
    }
}
