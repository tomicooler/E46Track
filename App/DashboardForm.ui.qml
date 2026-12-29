import QtQuick
import QtQuick.Controls

Rectangle {
    property alias yaw: yaw
    property alias steeringWheel: steeringWheel
    property alias brake: brake
    property alias kmphLabel: kmphLabel
    property alias throttle: throttle
    property alias rpm: rpm
    property alias latg: latg
    property alias slipAngle: slipAngle
    property int minSize: width > height ? height : width
    color: "transparent"

    Yaw {
        id: yaw
        anchors.horizontalCenter: steeringWheel.horizontalCenter
        anchors.verticalCenter: steeringWheel.verticalCenter
        width: steeringWheel.width * 1.8
        height: steeringWheel.height * 1.8
    }

    SteeringWheel {
        id: steeringWheel
        width: minSize * 0.4
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: -width * 0.34
        anchors.topMargin: width * 0.4
        antialiasing: true
        smooth: true
    }

    Pedal {
        id: brake
        anchors.verticalCenter: steeringWheel.verticalCenter
        anchors.verticalCenterOffset: steeringWheel.height * 2 / 5
        anchors.horizontalCenter: steeringWheel.horizontalCenter
        anchors.horizontalCenterOffset: -steeringWheel.width * 3 / 4
        height: steeringWheel.height
        width: height / 8
    }

    Label {
        id: kmphLabel
        text: qsTr("0")
        anchors.horizontalCenter: steeringWheel.horizontalCenter
        anchors.verticalCenter: steeringWheel.verticalCenter
        anchors.verticalCenterOffset: steeringWheel.height * 0.75
        font.bold: true
        font.pointSize: (minSize / 30) > 4 ? (minSize / 30) : 4
    }

    Pedal {
        id: throttle
        anchors.verticalCenter: brake.verticalCenter
        anchors.horizontalCenter: steeringWheel.horizontalCenter
        anchors.horizontalCenterOffset: steeringWheel.width * 3 / 4
        height: brake.height
        width: brake.width
    }

    Rpm {
        id: rpm
        width: steeringWheel.width * 2
        height: brake.width
        anchors.horizontalCenter: steeringWheel.horizontalCenter
        anchors.verticalCenter: steeringWheel.verticalCenter
        anchors.verticalCenterOffset: steeringWheel.height * 1.05
    }

    LateralG {
        id: latg
        width: rpm.width
        height: rpm.height
        anchors.horizontalCenter: rpm.horizontalCenter
        anchors.verticalCenter: rpm.verticalCenter
        anchors.verticalCenterOffset: rpm.height * 1.4
    }

    SlipAngle {
        id: slipAngle
        width: latg.width
        height: latg.height
        anchors.horizontalCenter: latg.horizontalCenter
        anchors.verticalCenter: latg.verticalCenter
        anchors.verticalCenterOffset: latg.height * 1.4
    }
}
