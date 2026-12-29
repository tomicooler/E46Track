import QtQuick
import com.tomicooler.e46track 1.0

WiFiInterfaceForm {
    property TCPInterface wifi

    protocol.onCurrentIndexChanged: {
        if (wifi) {
            wifi.setProtocol(protocol.currentIndex);
        }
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

    ebay.onLinkActivated: {
        Qt.openUrlExternally(link);
    }

    Component.onCompleted: {
        if (wifi) {
            wifi.setProtocol(protocol.currentIndex);
        }
    }
}
