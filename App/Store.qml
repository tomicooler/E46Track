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
    property alias model: facade.model
    property bool serialAvailable: true
    property alias logger: facade.logger
    property alias latencyMs: facade.latency
    property alias facade: facade
    property int serialDelay: 10
    property int wifiDelay: 0
    property int bluetoothDelay: 0
    property double steeringRatio: 15.4

    Component.onCompleted: {
        facade.setDelay(serialDelay);
        facade.model.setSteeringRatio(steeringRatio);
    }

    Connections {
        target: facade.model
        function onSteeringRatioChanged(ratio) {
            storeRoot.steeringRatio = ratio;
        }
    }

    InfoDialog {
        id: infoDialog
        anchors.fill: parent
    }

    Facade {
        id: facade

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
                storeRoot.wifiDelay = facade.delay;
            } else if (activeTransport === "bluetooth") {
                storeRoot.bluetoothDelay = facade.delay;
            } else {
                storeRoot.serialDelay = facade.delay;
            }
        }
    }

    Settings {
        property alias throttleAndRPMFrequency: facade.throttleAndRPMFrequency
        property alias speedFrequency: facade.speedFrequency
        property alias dscOffsetsFrequency: facade.dscOffsetsFrequency
        property alias dscSteeringAngleFrequency: facade.dscSteeringAngleFrequency
        property alias dscBrakeYawLatgFrequency: facade.dscBrakeYawLatgFrequency
        property alias serialDelay: storeRoot.serialDelay
        property alias wifiDelay: storeRoot.wifiDelay
        property alias bluetoothDelay: storeRoot.bluetoothDelay
        property alias responseTimeoutMs: facade.responseTimeoutMs
        property alias steeringRatio: storeRoot.steeringRatio
    }

    SerialInterface {
        id: serial

        onConnected: {
            activeTransport = "serial";
            facade.setDelay(storeRoot.serialDelay);
            facade.connected();
        }

        onDisconnected: {
            if (activeTransport === "serial") {
                facade.disconnected();
            }
        }

        onDataReceived: function(data) {
            if (activeTransport === "serial") {
                facade.dataReceived(data);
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
            facade.setDelay(storeRoot.wifiDelay);
            facade.connected();
        }

        onDisconnected: {
            if (activeTransport === "wifi") {
                facade.disconnected();
            }
        }

        onDataReceived: function(data) {
            if (activeTransport === "wifi") {
                facade.dataReceived(data);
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
            facade.setDelay(storeRoot.bluetoothDelay);
            facade.connected();
        }

        onDisconnected: {
            if (activeTransport === "bluetooth") {
                facade.disconnected();
            }
        }

        onDataReceived: function(data) {
            if (activeTransport === "bluetooth") {
                facade.dataReceived(data);
            }
        }

        onDisplayDialog: function(title, details) {
            infoDialog.displayDialog(title, details);
        }
    }
}
