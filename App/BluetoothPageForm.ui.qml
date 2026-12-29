import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore

Page {
    id: btPage
    width: 400
    height: 450

    property alias protocol: protocol
    property alias deviceList: deviceList
    property alias scanButton: scanButton
    property alias connectButton: connectButton
    property alias protocolHelp: protocolHelp
    property alias pinHint: pinHint
    property string savedDeviceName: ""
    property string savedDeviceAddress: ""

    title: qsTr("Bluetooth")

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
                    model: [qsTr("Raw K-Line"), qsTr("Deep OBD (CanAdapterElm)"), qsTr("PT-CAN (OBDLink / STN)")]
                    currentIndex: 1
                }

                Label {
                    text: qsTr("Device:")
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

                Item {
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 1
                }
                Button {
                    id: connectButton
                    Layout.fillWidth: true
                    text: qsTr("Connect")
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
                id: pinHint
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                opacity: 0.75
                font.pointSize: 9
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("Pair your adapter in system Bluetooth settings first, then tap Scan. Bridged Pin 7+8 reads DME + DSC; unbridged (Pin 7 only) reads DME only — use the 'DME Only' preset in Configuration.")
            }
        }
    }

    Settings {
        category: "Bluetooth"
        property alias deviceName: btPage.savedDeviceName
        property alias deviceAddress: btPage.savedDeviceAddress
        property alias protocol: protocol.currentIndex
    }
}
