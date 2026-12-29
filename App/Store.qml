import QtQuick
import QtCore
import com.tomicooler.e46track 1.0

Item {
    id: storeRoot

    property alias serial: serial
    property alias wifi: wifi
    property alias infoDialog: infoDialog
    property bool interfaceWifi: false
    property alias model: facade.model
    property bool serialAvailable: true
    property alias logger: facade.logger
    property alias latencyMs: facade.latency
    property alias facade: facade
    property int serialDelay: 10
    property int wifiDelay: 0

    Component.onCompleted: {
        facade.setDelay(serialDelay);
    }

    InfoDialog {
        id: infoDialog
        anchors.fill: parent
    }

    Facade {
        id: facade

        onSendData: {
            if (interfaceWifi) {
                wifi.sendData(data);
            } else {
                serial.sendData(data);
            }
        }

        onDelayChanged: {
            if (interfaceWifi) {
                storeRoot.wifiDelay = facade.delay;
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
        property alias responseTimeoutMs: facade.responseTimeoutMs
    }

    SerialInterface {
        id: serial

        onConnected: {
            interfaceWifi = false;
            facade.setDelay(storeRoot.serialDelay);
            facade.connected();
        }

        onDataReceived: {
            facade.dataReceived(data);
        }

        onDisplayDialog: {
            infoDialog.displayDialog(title, details);
        }
    }

    TCPInterface {
        id: wifi

        onConnected: {
            interfaceWifi = true;
            facade.setDelay(storeRoot.wifiDelay);
            facade.connected();
        }

        onDataReceived: {
            facade.dataReceived(data);
        }

        onDisplayDialog: {
            infoDialog.displayDialog(title, details);
        }
    }
}
