import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Page {
    id: page
    width: 420
    height: 640
    title: qsTr("Configuration")

    property alias presetAllButton: presetAllButton
    property alias presetDmeOnlyButton: presetDmeOnlyButton
    property alias throttleAndRPMFrequency: throttleAndRPMFrequency
    property alias speedFrequency: speedFrequency
    property alias dscOffsetsFrequency: dscOffsetsFrequency
    property alias dscSteeringAngleFrequency: dscSteeringAngleFrequency
    property alias dscBrakeYawLatgFrequency: dscBrakeYawLatgFrequency
    property alias requestDelay: requestDelay
    property alias responseTimeout: responseTimeout
    property alias steeringRackPreset: steeringRackPreset
    property alias steeringRatio: steeringRatio
    property alias ptCanInertialSource: ptCanInertialSource
    property alias imuMountOrientation: imuMountOrientation
    property alias calibrateImuButton: calibrateImuButton
    property alias imuStatusLabel: imuStatusLabel

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            width: Math.min(parent.width - 32, 520)
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 12

            Item {
                Layout.preferredHeight: 4
            }

            Label {
                text: qsTr("Presets")
                font.bold: true
                font.pointSize: 12
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Button {
                    id: presetAllButton
                    Layout.fillWidth: true
                    text: qsTr("All (Pin 7+8)")
                }

                Button {
                    id: presetDmeOnlyButton
                    Layout.fillWidth: true
                    text: qsTr("DME Only (Pin 7)")
                }
            }

            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                opacity: 0.7
                font.pointSize: 9
                text: qsTr("Use 'All (Pin 7+8)' when your adapter bridges Pin 7 & 8. Use 'DME Only' if unbridged (Pin 7 only cannot reach DSC).")
            }

            MenuSeparator {
                Layout.fillWidth: true
            }

            Label {
                text: qsTr("ECU Polling Schedule")
                font.bold: true
                font.pointSize: 12
            }

            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                opacity: 0.7
                font.pointSize: 9
                text: qsTr("Off disables a query. 1 polls every cycle; N polls once every N cycles (lower = faster updates).")
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Label {
                        text: qsTr("Throttle & RPM")
                        font.bold: true
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        opacity: 0.7
                        font.pointSize: 9
                        text: qsTr("DME (Pin 7) · Recommended: 1")
                    }
                }

                SpinBox {
                    id: throttleAndRPMFrequency
                    from: 0
                    to: 50
                    editable: true
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Label {
                        text: qsTr("Vehicle Speed (DME)")
                        font.bold: true
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        opacity: 0.7
                        font.pointSize: 9
                        text: qsTr("DME (Pin 7) · Slow 94-byte reply; GPS speed is preferred · Default: Off")
                    }
                }

                SpinBox {
                    id: speedFrequency
                    from: 0
                    to: 50
                    editable: true
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Label {
                        text: qsTr("Steering Angle")
                        font.bold: true
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        opacity: 0.7
                        font.pointSize: 9
                        text: qsTr("DSC (Pin 8) · Recommended: 1")
                    }
                }

                SpinBox {
                    id: dscSteeringAngleFrequency
                    from: 0
                    to: 50
                    editable: true
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Label {
                        text: qsTr("Brake, Yaw & Lat G")
                        font.bold: true
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        opacity: 0.7
                        font.pointSize: 9
                        text: qsTr("DSC (Pin 8) · Recommended: 1")
                    }
                }

                SpinBox {
                    id: dscBrakeYawLatgFrequency
                    from: 0
                    to: 50
                    editable: true
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Label {
                        text: qsTr("DSC Keep-Alive (Offsets)")
                        font.bold: true
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        opacity: 0.7
                        font.pointSize: 9
                        text: qsTr("DSC (Pin 8) · Prevents MK60 timeout · Default: 20")
                    }
                }

                SpinBox {
                    id: dscOffsetsFrequency
                    from: 0
                    to: 50
                    editable: true
                }
            }

            MenuSeparator {
                Layout.fillWidth: true
            }

            Label {
                text: qsTr("Timing & Latency")
                font.bold: true
                font.pointSize: 12
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Label {
                        text: qsTr("Request Delay")
                        font.bold: true
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        opacity: 0.7
                        font.pointSize: 9
                        text: qsTr("Pause after each response. 15–20 ms for Deep OBD Bluetooth; 0–15 ms for WiFi; 10–15 ms for USB cable.")
                    }
                }

                SpinBox {
                    id: requestDelay
                    from: 0
                    to: 100
                    stepSize: 5
                    editable: true
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Label {
                        text: qsTr("Response Timeout")
                        font.bold: true
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        opacity: 0.7
                        font.pointSize: 9
                        text: qsTr("Retry wait if an ECU frame is dropped. Default: 2000 ms.")
                    }
                }

                SpinBox {
                    id: responseTimeout
                    from: 100
                    to: 5000
                    stepSize: 50
                    editable: true
                }
            }

            MenuSeparator {
                Layout.fillWidth: true
            }

            Label {
                text: qsTr("Vehicle / Steering (Slip Angle)")
                font.bold: true
                font.pointSize: 12
            }

            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                opacity: 0.7
                font.pointSize: 9
                text: qsTr("Used to calculate understeer/oversteer slip angle (E46 wheelbase 2.731 m, active above 15 km/h). Yellow Tag (712) and Purple Tag (067) share the same 13.7:1 ratio.")
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    text: qsTr("Steering Rack")
                    font.bold: true
                }

                ComboBox {
                    id: steeringRackPreset
                    Layout.fillWidth: true
                    model: [
                        qsTr("E46 M3 Standard (15.4:1, ~3.2 turns)"),
                        qsTr("E46 M3 ZCP / CSL (14.5:1, ~3.0 turns)"),
                        qsTr("E46 330i Yellow / Purple Tag (13.7:1, ~3.0 turns)"),
                        qsTr("BMW Z3 Linear (13.1:1, ~2.7 turns)"),
                        qsTr("Black Label Quick Rack (11.5:1, ~2.5 turns)"),
                        qsTr("Custom")
                    ]
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Label {
                        text: qsTr("Steering Ratio")
                        font.bold: true
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        opacity: 0.7
                        font.pointSize: 9
                        text: qsTr("Steering wheel to road-wheel ratio (e.g. 13.7:1).")
                    }
                }

                SpinBox {
                    id: steeringRatio
                    from: 50
                    to: 300
                    stepSize: 1
                    editable: true
                }
            }

            MenuSeparator {
                Layout.fillWidth: true
            }

            Label {
                text: qsTr("PT-CAN Yaw & Lateral G")
                font.bold: true
                font.pointSize: 12
            }

            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                opacity: 0.7
                font.pointSize: 9
                text: qsTr("Choose the yaw rate, lateral G, and slip-angle source in PT-CAN mode (ignored in K-Line mode). Use Phone IMU for a rigid phone mount or MK60 CAN (0x1F3) to read the car's Bosch DSC sensor directly.")
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    text: qsTr("Source")
                    font.bold: true
                }

                ComboBox {
                    id: ptCanInertialSource
                    Layout.fillWidth: true
                    model: [
                        qsTr("Off"),
                        qsTr("Phone IMU"),
                        qsTr("MK60 CAN (0x1F3)")
                    ]
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    text: qsTr("Mount")
                    font.bold: true
                }

                ComboBox {
                    id: imuMountOrientation
                    Layout.fillWidth: true
                    model: [
                        qsTr("Facing driver (dash / windshield)"),
                        qsTr("Flat (screen up, top forward)"),
                        qsTr("Facing forward (windshield camera)")
                    ]
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Button {
                    id: calibrateImuButton
                    text: qsTr("Calibrate IMU")
                }

                Label {
                    id: imuStatusLabel
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    opacity: 0.75
                    font.pointSize: 9
                }
            }

            Item {
                Layout.preferredHeight: 12
            }
        }
    }
}
