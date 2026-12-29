import QtQuick
import QtQuick.Controls

Rectangle {
    id: wheel

    property color backgroundColor: "black"
    property color indicatorColor: "red"
    property alias label: label

    width: 80
    height: width
    radius: width / 2
    color: Qt.rgba(0.86, 0.88, 0.90, 0.78)
    border.width: width / 10
    border.color: backgroundColor
    antialiasing: true

    // Horizontal spoke inset inside the rim so square ends never protrude
    Rectangle {
        width: wheel.width - wheel.border.width
        height: wheel.border.width
        color: backgroundColor
        antialiasing: true
        anchors.centerIn: wheel
    }

    // Bottom vertical spoke inset inside the rim
    Rectangle {
        width: wheel.border.width
        height: (wheel.height - wheel.border.width) / 2
        color: backgroundColor
        antialiasing: true
        anchors.horizontalCenter: wheel.horizontalCenter
        anchors.top: wheel.verticalCenter
    }

    // Center hub
    Rectangle {
        width: wheel.width / 3
        height: wheel.height / 3
        color: backgroundColor
        antialiasing: true
        radius: width / 2
        anchors.centerIn: parent
    }

    // Thin motorsport 12 o'clock center stripe across the top rim
    Rectangle {
        width: Math.max(2, wheel.border.width * 0.35)
        height: wheel.border.width
        color: wheel.indicatorColor
        antialiasing: true
        anchors.top: wheel.top
        anchors.horizontalCenter: wheel.horizontalCenter
    }

    Label {
        id: label
        anchors.centerIn: wheel
        color: "white"
        font.bold: true
        font.pointSize: (wheel.width / 14) > 4 ? (wheel.width / 14) : 4
        rotation: 0 - parent.rotation
    }
}
