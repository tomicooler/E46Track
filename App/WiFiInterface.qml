import QtQuick
import com.tomicooler.e46track 1.0

WiFiInterfaceForm {
    property TCPInterface wifi

    connectButton.enabled: !wifi.connecting
    connectButton.onClicked: {
        wifi.connectToHost(host.text, Number(port.text));
    }

    ebay.onLinkActivated: {
        Qt.openUrlExternally(link);
    }
}
