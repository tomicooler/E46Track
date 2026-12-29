import QtQuick
import QtQuick.Controls.Material

Rectangle {
    width: 15
    height: 25

    property alias positionIndicator: positionIndicator
    property color backgroundColor: "black"
    property color indicatorColor: "red"

    color: backgroundColor

    Rectangle {
        id: positionIndicator

        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        width: parent.width
        height: 0
        color: indicatorColor
    }
}
