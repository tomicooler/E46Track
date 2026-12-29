import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore

Page {
    width: 400
    height: 400
    property alias protocol: protocol
    property alias connectButton: connectButton
    property alias port: port
    property alias host: host
    property alias ebay: ebay

    title: qsTr("WiFi")

    GridLayout {
        id: layout
        anchors.centerIn: parent
        width: Math.min(parent.width - 32, 400)
        columns: 2
        columnSpacing: 8
        rowSpacing: 8

        Label {
            text: qsTr("Protocol:")
        }
        ComboBox {
            id: protocol
            Layout.fillWidth: true
            model: [qsTr("Raw K-Line"), qsTr("Deep OBD / WiFi K+DCAN")]
            currentIndex: 1
        }
        Label {
            text: qsTr("Host:")
        }
        TextField {
            id: host
            Layout.fillWidth: true
            text: "192.168.0.10"
            placeholderText: qsTr("192.168.0.10")
        }
        Label {
            text: qsTr("Port:")
        }
        TextField {
            id: port
            Layout.fillWidth: true
            text: "35000"
            placeholderText: qsTr("35000")
            inputMethodHints: Qt.ImhFormattedNumbersOnly
        }
        Rectangle {
            width: 3
            height: 3
            color: "transparent"
        }
        Button {
            id: connectButton
            Layout.fillWidth: true
            text: qsTr("Connect")
            enabled: host.length > 0 && port.length > 0
        }
    }

    Label {
        id: ebay
        anchors.top: layout.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.margins: 10
        text: qsTr("OBDII Wifi: <a href=\"https://www.ebay.com/usr/catastefy\">ebay - catastefy</a>")
        wrapMode: Text.Wrap
    }

    Label {
        anchors.top: ebay.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.margins: 10
        visible: Qt.platform.os == "android"
        text: qsTr("NOTE: turn off mobile data and connect to OBDII wifi.")
        wrapMode: Text.Wrap
    }

    Settings {
        property alias host: host.text
        property alias port: port.text
        property alias wifiProtocol: protocol.currentIndex
    }
}
