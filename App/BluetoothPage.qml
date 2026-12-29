import QtQuick
import com.tomicooler.e46track 1.0

BluetoothPageForm {
    id: root
    property BluetoothInterface bluetooth

    function selectedDevice() {
        if (!bluetooth || deviceList.currentIndex < 0 || deviceList.currentIndex >= bluetooth.devices.length)
            return null;
        return bluetooth.devices[deviceList.currentIndex];
    }

    deviceList.model: bluetooth ? bluetooth.devices : []
    deviceList.onActivated: {
        let dev = selectedDevice();
        if (dev) {
            savedDeviceName = dev.name;
            savedDeviceAddress = dev.address;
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

    protocolHelp.text: protocol.currentIndex === 2
        ? qsTr("500 kbps E46 PT-CAN via OBDLink LX / MX+ / STN11xx (requires PT-CAN wired to OBD2 Pins 6 &amp; 14; reads RPM, throttle, front wheel speed &amp; steering at 50–100 Hz): " +
               "<a href=\"https://github.com/tomicooler/E46Track/blob/master/doc/pt-can.md\">PT-CAN Guide</a> · " +
               "<a href=\"https://github.com/tomicooler/E46Track/blob/master/doc/adapters.md\">Supported Adapters</a>")
        : protocol.currentIndex === 1
        ? qsTr("Deep OBD Bluetooth firmware (<code>CanAdapterElm</code>): " +
               "<a href=\"https://github.com/uholeschak/ediabaslib/blob/master/docs/Replacement_firmware_for_ELM327.md\">ELM327 Replacement Firmware</a> · " +
               "<a href=\"https://github.com/uholeschak/ediabaslib/blob/master/docs/AdapterTypes.md\">Adapter Types</a>")
        : qsTr("Raw K-Line (transparent 9600 8E1 Bluetooth-to-UART bridge, e.g. HC-05 / ESP32 + L9637D): " +
               "<a href=\"https://github.com/tomicooler/E46Track/blob/master/doc/raw-kline-bridge.md\">Raw K-Line Bridge Guide</a> · " +
               "<a href=\"https://github.com/tomicooler/E46Track/blob/master/doc/adapters.md\">Supported Adapters</a>")

    protocolHelp.onLinkActivated: function(link) {
        Qt.openUrlExternally(link);
    }

    connectButton.enabled: bluetooth && !bluetooth.connecting && (bluetooth.isConnected || selectedDevice() !== null)
    connectButton.text: bluetooth && bluetooth.isConnected ? qsTr("Disconnect") : qsTr("Connect")
    connectButton.onClicked: {
        if (!bluetooth)
            return;
        if (bluetooth.isConnected) {
            bluetooth.disconnectFromDevice();
        } else {
            let dev = selectedDevice();
            if (!dev)
                return;
            savedDeviceName = dev.name;
            savedDeviceAddress = dev.address;
            bluetooth.setProtocol(protocol.currentIndex);
            bluetooth.connectToDevice(dev.address);
        }
    }

    Component.onCompleted: {
        if (bluetooth) {
            bluetooth.setProtocol(protocol.currentIndex);
            if (savedDeviceAddress.length > 0) {
                bluetooth.rememberDevice(savedDeviceName, savedDeviceAddress);
                deviceList.currentIndex = 0;
            }
        }
    }
}
