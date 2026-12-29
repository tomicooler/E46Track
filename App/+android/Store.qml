import QtQuick
import QtCore
import com.tomicooler.e46track 1.0

Item {
    id: storeRoot

    property alias wifi: wifi
    property alias infoDialog: infoDialog
    property alias model: facade.model
    property alias serial: serial
    property bool serialAvailable: false
    property alias logger: facade.logger
    property alias latencyMs: facade.latency
    property alias facade: facade
    property int wifiDelay: 0

    Component.onCompleted: {
        facade.setDelay(wifiDelay);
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

        onSendData: {
            wifi.sendData(data);
        }

        onDelayChanged: {
            storeRoot.wifiDelay = facade.delay;
        }
    }

    Settings {
        property alias throttleAndRPMFrequency: facade.throttleAndRPMFrequency
        property alias speedFrequency: facade.speedFrequency
        property alias dscOffsetsFrequency: facade.dscOffsetsFrequency
        property alias dscSteeringAngleFrequency: facade.dscSteeringAngleFrequency
        property alias dscBrakeYawLatgFrequency: facade.dscBrakeYawLatgFrequency
        property alias wifiDelay: storeRoot.wifiDelay
        property alias responseTimeoutMs: facade.responseTimeoutMs
    }

    TCPInterface {
        id: wifi

        onConnected: {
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
