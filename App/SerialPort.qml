import QtQuick
import com.tomicooler.e46track 1.0

SerialPortForm {
    property SerialInterface serial

    ports.model: serial.portNames()
    bauds.model: serial.standardBaudRates()

    open.text: serial && serial.isConnected ? qsTr("Close") : qsTr("Open")
    open.onClicked: {
        if (serial.isConnected) {
            serial.close();
        } else {
            serial.setBaud(Number(bauds.currentText));
            serial.setPort(ports.currentText);
            serial.open();
        }
    }

    Component.onCompleted: {
        ports.currentIndex = ports.find(serial.port);
        bauds.currentIndex = bauds.find(serial.baud);
    }
}
