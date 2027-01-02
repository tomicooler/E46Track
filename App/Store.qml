import QtQuick
import QtCore
import com.tomicooler.e46track 1.0

Item {
    id: storeRoot

    property alias serial: serial
    property alias wifi: wifi
    property alias bluetooth: bluetooth
    property alias infoDialog: infoDialog
    property string activeTransport: "serial"
    property alias model: facadeObject.model
    property bool serialAvailable: true
    property bool isAndroid: false
    property alias logger: facadeObject.logger
    property alias latencyMs: facadeObject.latency
    property alias facade: facadeObject
    property int serialDelay: 10
    property int wifiDelay: 10
    property int bluetoothDelay: 10
    property double steeringRatio: 15.4
    property bool showTelemetryChart: true
    property bool horizontalChartLayout: false

    Component.onCompleted: {
        facadeObject.setDelay(serialDelay);
        facadeObject.model.setSteeringRatio(steeringRatio);
    }

    Connections {
        target: facadeObject.model
        function onSteeringRatioChanged(ratio) {
            storeRoot.steeringRatio = ratio;
        }
    }

    Connections {
        target: facadeObject.logger
        function onError(message) {
            infoDialog.displayDialog(qsTr("Recording"), message);
        }
    }

    InfoDialog {
        id: infoDialog
        anchors.fill: parent
    }

    Facade {
        id: facadeObject

        onSendData: function(data) {
            if (activeTransport === "wifi") {
                wifi.sendData(data);
            } else if (activeTransport === "bluetooth") {
                bluetooth.sendData(data);
            } else {
                serial.sendData(data);
            }
        }

        onDelayChanged: {
            if (activeTransport === "wifi") {
                storeRoot.wifiDelay = facadeObject.delay;
            } else if (activeTransport === "bluetooth") {
                storeRoot.bluetoothDelay = facadeObject.delay;
            } else {
                storeRoot.serialDelay = facadeObject.delay;
            }
        }

        onCanError: function(message) {
            infoDialog.displayDialog(qsTr("PT-CAN interface"), message);
        }
    }

    Settings {
        property alias throttleAndRPMFrequency: facadeObject.throttleAndRPMFrequency
        property alias speedFrequency: facadeObject.speedFrequency
        property alias dscOffsetsFrequency: facadeObject.dscOffsetsFrequency
        property alias dscSteeringAngleFrequency: facadeObject.dscSteeringAngleFrequency
        property alias dscBrakeYawLatgFrequency: facadeObject.dscBrakeYawLatgFrequency
        property alias serialDelay: storeRoot.serialDelay
        property alias wifiDelay: storeRoot.wifiDelay
        property alias bluetoothDelay: storeRoot.bluetoothDelay
        property alias responseTimeoutMs: facadeObject.responseTimeoutMs
        property alias steeringRatio: storeRoot.steeringRatio
        property alias ptCanInertialSource: facadeObject.ptCanInertialSource
        property alias imuMountOrientation: facadeObject.imuMountOrientation
        property alias showTelemetryChart: storeRoot.showTelemetryChart
        property alias horizontalChartLayout: storeRoot.horizontalChartLayout
        property alias chartWindowSeconds: facadeObject.chartWindowSeconds
    }

    SerialInterface {
        id: serial

        onConnected: {
            activeTransport = "serial";
            facadeObject.setMode(0);
            facadeObject.setDelay(storeRoot.serialDelay);
            facadeObject.connected();
        }

        onDisconnected: {
            if (activeTransport === "serial") {
                facadeObject.disconnected();
            }
        }

        onDataReceived: function(data) {
            if (activeTransport === "serial") {
                facadeObject.dataReceived(data);
            }
        }

        onDisplayDialog: function(title, details) {
            infoDialog.displayDialog(title, details);
        }
    }

    TCPInterface {
        id: wifi

        onConnected: {
            activeTransport = "wifi";
            facadeObject.setMode(wifi.protocol === 2 ? 1 : 0);
            facadeObject.setDelay(storeRoot.wifiDelay);
            facadeObject.connected();
        }

        onDisconnected: {
            if (activeTransport === "wifi") {
                facadeObject.disconnected();
            }
        }

        onDataReceived: function(data) {
            if (activeTransport === "wifi") {
                facadeObject.dataReceived(data);
            }
        }

        onDisplayDialog: function(title, details) {
            infoDialog.displayDialog(title, details);
        }
    }

    BluetoothInterface {
        id: bluetooth

        onConnected: {
            activeTransport = "bluetooth";
            facadeObject.setMode(bluetooth.protocol === 2 ? 1 : 0);
            facadeObject.setDelay(storeRoot.bluetoothDelay);
            facadeObject.connected();
        }

        onDisconnected: {
            if (activeTransport === "bluetooth") {
                facadeObject.disconnected();
            }
        }

        onDataReceived: function(data) {
            if (activeTransport === "bluetooth") {
                facadeObject.dataReceived(data);
            }
        }

        onDisplayDialog: function(title, details) {
            infoDialog.displayDialog(title, details);
        }
    }
}
