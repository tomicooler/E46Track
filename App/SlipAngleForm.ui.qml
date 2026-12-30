import QtQuick
import QtQuick.Controls

Rectangle {
    id: slipRoot
    property alias oversteerLabel: oversteerLabel
    property alias valueLabel: valueLabel
    property alias understeerLabel: understeerLabel

    width: 200
    height: 16
    radius: height / 2
    color: Qt.rgba(0.220, 0.239, 0.278, 0.855)

    Label {
        id: oversteerLabel
        anchors.left: parent.left
        anchors.leftMargin: slipRoot.height * 0.45
        anchors.verticalCenter: parent.verticalCenter
        text: qsTr("OVERSTEER")
        font.bold: true
        font.pointSize: (slipRoot.height * 0.45) > 5 ? (slipRoot.height * 0.45) : 5
        visible: false
    }

    Label {
        id: valueLabel
        anchors.centerIn: parent
        text: qsTr("--")
        font.bold: true
        font.pointSize: (slipRoot.height * 0.52) > 5 ? (slipRoot.height * 0.52) : 5
    }

    Label {
        id: understeerLabel
        anchors.right: parent.right
        anchors.rightMargin: slipRoot.height * 0.45
        anchors.verticalCenter: parent.verticalCenter
        text: qsTr("UNDERSTEER")
        font.bold: true
        font.pointSize: (slipRoot.height * 0.45) > 5 ? (slipRoot.height * 0.45) : 5
        visible: false
    }
}
