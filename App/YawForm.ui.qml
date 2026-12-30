import QtQuick
import QtQuick.Controls

Rectangle {
    id: wheel

    property alias label: label

    width: 80
    height: width
    radius: width / 2
    color: "transparent"
    border.width: width / 10
    border.color: "transparent"

    Rectangle {
        id: arrow
        width: wheel.border.width
        height: wheel.border.width
        radius: width / 2
        color: "#0D0F12"
        border.width: Math.max(2, width * 0.14)
        border.color: Qt.rgba(0.220, 0.239, 0.278, 0.855)
        antialiasing: true

        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter

        Label {
            text: qsTr("↑")
            anchors.centerIn: parent
            color: "white"
            font.bold: true
            font.pointSize: label.font.pointSize
        }
    }

    Rectangle {
        anchors.horizontalCenter: arrow.horizontalCenter
        anchors.top: arrow.bottom
        anchors.topMargin: 2
        width: label.implicitWidth + 10
        height: label.implicitHeight + 4
        radius: height / 2
        color: Qt.rgba(0.220, 0.239, 0.278, 0.855)
        antialiasing: true

        Label {
            id: label
            anchors.centerIn: parent
            color: "#F0F4F8"
            font.bold: true
            font.pointSize: (wheel.width / 24) > 4 ? (wheel.width / 24) : 4
            antialiasing: true
        }
    }
}
