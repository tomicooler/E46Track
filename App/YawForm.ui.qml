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
        color: "black"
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
        color: Qt.rgba(0.86, 0.88, 0.90, 0.78)
        antialiasing: true

        Label {
            id: label
            anchors.centerIn: parent
            color: "#1A1D24"
            font.bold: true
            font.pointSize: (wheel.width / 24) > 4 ? (wheel.width / 24) : 4
            antialiasing: true
        }
    }
}
