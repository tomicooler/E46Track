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

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            width: Math.min(parent.width - 32, 520)
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 12

            Item {
                height: 4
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
                        text: qsTr("Pause after each response. 0 ms for Deep OBD/WiFi; 5–15 ms for USB cable.")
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
                        text: qsTr("Retry wait if an ECU frame is dropped. Default: 500 ms.")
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

            Item {
                height: 12
            }
        }
    }
}
