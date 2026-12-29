import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore

Page {
    width: 400
    height: 450

    property alias protocol: protocol
    property alias deviceList: deviceList
    property alias scanButton: scanButton
    property alias address: address
    property alias connectButton: connectButton

    title: qsTr("Bluetooth")

    GridLayout {
        id: layout
        anchors.centerIn: parent
        width: Math.min(parent.width - 32, 420)
        columns: 2
        columnSpacing: 8
        rowSpacing: 8

        Label {
            text: qsTr("Protocol:")
        }
        ComboBox {
            id: protocol
            Layout.fillWidth: true
            model: [qsTr("Raw K-Line"), qsTr("Deep OBD (CanAdapterElm)")]
            currentIndex: 1
        }

        Label {
            text: qsTr("Devices:")
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            ComboBox {
                id: deviceList
                Layout.fillWidth: true
                textRole: "name"
            }

            Button {
                id: scanButton
                text: qsTr("Scan")
            }
        }

        Label {
            text: qsTr("Address:")
        }
        TextField {
            id: address
            Layout.fillWidth: true
            placeholderText: qsTr("00:11:22:33:44:55")
        }

        Item {
            width: 1
            height: 1
        }
        Button {
            id: connectButton
            Layout.fillWidth: true
            text: qsTr("Connect")
            enabled: address.length > 0
        }
    }

    Label {
        anchors.top: layout.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 16
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: qsTr("Deep OBD adapter: bridge Pin 7+8 for DME + DSC, or unbridged for DME only (set DSC frequencies to 0 in Configuration).")
    }

    Settings {
        category: "Bluetooth"
        property alias address: address.text
        property alias protocol: protocol.currentIndex
    }
}
