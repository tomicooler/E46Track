import QtQuick
import com.tomicooler.e46track 1.0

BluetoothPageForm {
    property BluetoothInterface bluetooth

    deviceList.model: bluetooth ? bluetooth.devices : []
    deviceList.onActivated: {
        if (bluetooth && deviceList.currentIndex >= 0 && deviceList.currentIndex < bluetooth.devices.length) {
            address.text = bluetooth.devices[deviceList.currentIndex].address;
        }
    }

    scanButton.text: bluetooth && bluetooth.scanning ? qsTr("Stop") : qsTr("Scan")
    scanButton.onClicked: {
        if (!bluetooth)
            return;
        if (bluetooth.scanning) {
            bluetooth.stopDiscovery();
        } else {
            bluetooth.startDiscovery();
        }
    }

    protocol.onCurrentIndexChanged: {
        if (bluetooth) {
            bluetooth.setProtocol(protocol.currentIndex);
        }
    }

    connectButton.enabled: bluetooth && !bluetooth.connecting && (bluetooth.isConnected || address.length > 0)
    connectButton.text: bluetooth && bluetooth.isConnected ? qsTr("Disconnect") : qsTr("Connect")
    connectButton.onClicked: {
        if (!bluetooth)
            return;
        if (bluetooth.isConnected) {
            bluetooth.disconnectFromDevice();
        } else {
            bluetooth.setProtocol(protocol.currentIndex);
            bluetooth.connectToDevice(address.text);
        }
    }

    Component.onCompleted: {
        if (bluetooth) {
            bluetooth.setProtocol(protocol.currentIndex);
        }
    }
}
