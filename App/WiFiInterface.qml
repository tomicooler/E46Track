import QtQuick
import com.tomicooler.e46track 1.0

WiFiInterfaceForm {
    property TCPInterface wifi

    protocol.onCurrentIndexChanged: {
        if (wifi) {
            wifi.setProtocol(protocol.currentIndex);
        }
    }

    protocolHelp.text: protocol.currentIndex === 2
        ? qsTr("500 kbps E46 PT-CAN via WiFi STN/OBDLink adapter (or local <code>TestServer --can</code> on 127.0.0.1:35000): " +
               "<a href=\"https://github.com/tomicooler/E46Track/blob/master/doc/pt-can.md\">PT-CAN Guide</a>")
        : protocol.currentIndex === 1
        ? qsTr("Deep OBD WiFi / port 35000 WiFi K+DCAN firmware (<code>CanAdapterElm</code>): " +
               "<a href=\"https://github.com/uholeschak/ediabaslib/blob/master/docs/Replacement_firmware_for_ELM327.md\">ELM327 Replacement Firmware</a> · " +
               "<a href=\"https://github.com/uholeschak/ediabaslib/blob/master/docs/AdapterTypes.md\">Adapter Types</a>")
        : qsTr("Raw K-Line over TCP (no adapter header — for <code>ser2net</code> / <code>socat</code> USB-to-WiFi bridges or DIY ESP32 K-Line adapters): " +
               "<a href=\"https://github.com/tomicooler/E46Track/blob/master/doc/raw-kline-bridge.md\">ser2net / socat How-To</a>")

    protocolHelp.onLinkActivated: function(link) {
        Qt.openUrlExternally(link);
    }

    connectButton.enabled: wifi && !wifi.connecting && (wifi.isConnected || (host.length > 0 && port.length > 0))
    connectButton.text: wifi && wifi.isConnected ? qsTr("Disconnect") : qsTr("Connect")
    connectButton.onClicked: {
        if (!wifi)
            return;
        if (wifi.isConnected) {
            wifi.disconnectFromHost();
        } else {
            wifi.setProtocol(protocol.currentIndex);
            wifi.connectToHost(host.text, Number(port.text));
        }
    }

    Component.onCompleted: {
        if (wifi) {
            wifi.setProtocol(protocol.currentIndex);
        }
    }
}
