import QtQuick
import QtCore
import com.tomicooler.e46track 1.0

Item {
    id: storeRoot

    property alias wifi: wifi
    property alias bluetooth: bluetooth
    property alias infoDialog: infoDialog
    property string activeTransport: "bluetooth"
    property alias model: facade.model
    property alias serial: serial
    property bool serialAvailable: false
    property alias logger: facade.logger
    property alias latencyMs: facade.latency
    property alias facade: facade
    property int wifiDelay: 0
    property int bluetoothDelay: 0
    property double steeringRatio: 15.4

    Component.onCompleted: {
        facade.setDelay(bluetoothDelay);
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

    Item {
        id: serial
    }

    Facade {
        id: facade

        onSendData: function(data) {
            if (activeTransport === "bluetooth") {
                bluetooth.sendData(data);
            } else {
                wifi.sendData(data);
            }
        }

        onDelayChanged: {
            if (activeTransport === "bluetooth") {
                storeRoot.bluetoothDelay = facade.delay;
            } else {
                storeRoot.wifiDelay = facade.delay;
            }
        }
    }

    Settings {
        property alias throttleAndRPMFrequency: facade.throttleAndRPMFrequency
        property alias speedFrequency: facade.speedFrequency
        property alias dscOffsetsFrequency: facade.dscOffsetsFrequency
        property alias dscSteeringAngleFrequency: facade.dscSteeringAngleFrequency
        property alias dscBrakeYawLatgFrequency: facade.dscBrakeYawLatgFrequency
        property alias wifiDelay: storeRoot.wifiDelay
        property alias bluetoothDelay: storeRoot.bluetoothDelay
        property alias responseTimeoutMs: facade.responseTimeoutMs
        property alias steeringRatio: storeRoot.steeringRatio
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
