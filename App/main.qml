import QtQuick
import QtQuick.Window
import QtQuick.Controls
import com.tomicooler.e46track 1.0

ApplicationWindow {
    visible: true
    width: 1020
    height: 720
    title: qsTr("E46Track")

    header: ToolBar {
        contentHeight: toolButton.implicitHeight

        ToolButton {
            id: toolButton
            icon.name: stackView.depth > 1 ? qsTr("Back") : qsTr("Settings")
            icon.source: stackView.depth > 1 ? "qrc:/icons/navigate_before-black-48dp.svg" : "qrc:/icons/settings-black-48dp.svg"
            onClicked: {
                if (stackView.depth > 1) {
                    stackView.pop()
                } else {
                    drawer.open()
                }
            }
        }

        Label {
            id: title
            text: stackView.currentItem.title
            anchors.centerIn: parent
        }
    }

    Store {
        id: store
        anchors.fill: parent
    }

    Drawer {
        id: drawer
        width: parent.width * 0.4
        height: parent.height

        Column {
            anchors.fill: parent

            ItemDelegate {
                text: qsTr("Configuration")
                width: parent.width
                onClicked: {
                    stackView.push(configpage)
                    drawer.close()
                }
            }

            ItemDelegate {
                text: qsTr("SerialPort")
                width: parent.width
                visible: store.serialAvailable
                onClicked: {
                    stackView.push(serialport)
                    drawer.close()
                }
            }

            ItemDelegate {
                text: qsTr("Bluetooth")
                width: parent.width
                onClicked: {
                    stackView.push(bluetoothpage)
                    drawer.close()
                }
            }

            ItemDelegate {
                text: qsTr("WiFi")
                width: parent.width
                onClicked: {
                    stackView.push(wifipage)
                    drawer.close()
                }
            }

            ItemDelegate {
                text: qsTr("Replay")
                width: parent.width
                onClicked: {
                    stackView.push(replaypage)
                    drawer.close()
                }
            }
        }
    }

    Component {
        id: configpage
        Configuration {
            facade: store.facade
            width: stackView.width
            height: stackView.height
        }
    }

    Component {
        id: dashboard
        Main {
            width: stackView.width
            height: stackView.height
            model: store.model
            history: store.facade.history
            logger: store.logger
            latencyMs: store.latencyMs
            kmphDisabled: !store.facade.canMode && store.facade.speedFrequency == 0 && !store.facade.hasLocation
            hasBrake: store.facade.hasBrake
            hasYaw: store.facade.hasYaw
            hasLatg: store.facade.hasLatg
            isAndroid: store.isAndroid
            showTelemetryChart: store.showTelemetryChart
            onShowTelemetryChartChanged: store.showTelemetryChart = showTelemetryChart
            horizontalChartLayout: store.horizontalChartLayout
            onHorizontalChartLayoutChanged: store.horizontalChartLayout = horizontalChartLayout
        }
    }

    Component {
        id: serialport
        SerialPort {
            serial: store.serial
            width: stackView.width
            height: stackView.height
        }
    }

    Component {
        id: bluetoothpage
        BluetoothPage {
            bluetooth: store.bluetooth
            width: stackView.width
            height: stackView.height
        }
    }

    Component {
        id: wifipage
        WiFiInterface {
            wifi: store.wifi
            width: stackView.width
            height: stackView.height
        }
    }

    Component {
        id: replaypage
        Replay {
            steeringRatio: store.steeringRatio
            isAndroid: store.isAndroid
            showTelemetryChart: store.showTelemetryChart
            horizontalChartLayout: store.horizontalChartLayout
            onHorizontalChartLayoutChanged: store.horizontalChartLayout = horizontalChartLayout
            chartWindowSeconds: store.facade.chartWindowSeconds
            width: stackView.width
            height: stackView.height
        }
    }

    StackView {
        id: stackView
        initialItem: dashboard
        anchors.fill: parent
    }

    Component.onCompleted: {
        setX(Screen.width / 2 - width / 2);
        setY(Screen.height / 2 - height / 2);
        store.infoDialog.displayDialog(qsTr("Welcome to E46Track"),
                                       qsTr("E46Track is a \"not so serious\" Real-Time Telemetry application for BMW E46 M3 owners. " +
                                            "It is more like a toy due to latency problems.<br/><br/>" +
                                            "<b>What data is collected?</b>" +
                                            "<ul>" +
                                            "<li>Engine RPM</li>" +
                                            "<li>Steering angle (°)</li>" +
                                            "<li>Yaw rate (°/s)</li>" +
                                            "<li>Lateral G (g)</li>" +
                                            "<li>Brake pressure (bar)</li>" +
                                            "<li>Throttle sensor position (V)</li>" +
                                            "<li>Speed (km/h)</li>" +
                                            "<li>Latitude, longitude, altitude, bearing (if available)</li>" +
                                            "</ul>" +
                                            "<br/><br/>This is an open source project - <a href=\"https://github.com/tomicooler/E46Track\">GitHub</a> - feel free to contribute.<br/>"
                                             ));
    }
}
