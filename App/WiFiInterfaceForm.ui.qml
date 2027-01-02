import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore

Page {
    width: 400
    height: 450
    property alias protocol: protocol
    property alias connectButton: connectButton
    property alias port: port
    property alias host: host
    property alias protocolHelp: protocolHelp

    title: qsTr("WiFi")

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            width: Math.min(parent.width - 32, 420)
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 12

            Item {
                Layout.preferredHeight: 8
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 8
                rowSpacing: 10

                Label {
                    text: qsTr("Protocol:")
                }
                ComboBox {
                    id: protocol
                    Layout.fillWidth: true
                    model: [qsTr("Raw K-Line"), qsTr("Deep OBD / WiFi K+DCAN"), qsTr("PT-CAN (OBDLink / STN)")]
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
                Item {
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 1
                }
                Button {
                    id: connectButton
                    Layout.fillWidth: true
                    text: qsTr("Connect")
                    enabled: host.length > 0 && port.length > 0
                }
            }

            Label {
                id: protocolHelp
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                textFormat: Text.RichText
                horizontalAlignment: Text.AlignHCenter
            }

            Label {
                Layout.fillWidth: true
                visible: Qt.platform.os == "android"
                opacity: 0.75
                font.pointSize: 9
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("NOTE: turn off mobile data and connect to the OBDII WiFi hotspot.")
                wrapMode: Text.Wrap
            }
        }
    }

    Settings {
        property alias host: host.text
        property alias port: port.text
        property alias wifiProtocol: protocol.currentIndex
    }
}
