import QtQuick
import QtQuick.Controls

Item {
    id: wheel

    property color backgroundColor: "#0D0F12"
    property color outlineColor: "#383D47"
    property double outlineOpacity: 0.855
    property color indicatorColor: "#FF3B47"
    property alias label: label

    readonly property double rimWidth: width / 10
    readonly property double outlineWidth: Math.max(2, width * 0.025)
    readonly property double hubDiameter: width / 3
    readonly property double spokeSpan: Math.max(0, width - rimWidth - outlineWidth * 2)

    width: 80
    height: width

    // Pass 1: Unified dark-gray outline silhouette (outer ring outside + inside,
    // horizontal spoke, bottom vertical spoke, and center hub). Rendered as a
    // single translucent layer so overlapping outline junctions stay uniform.
    Item {
        anchors.fill: parent
        layer.enabled: true
        layer.smooth: true
        opacity: wheel.outlineOpacity

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: "transparent"
            border.width: wheel.rimWidth + wheel.outlineWidth * 2
            border.color: wheel.outlineColor
            antialiasing: true
        }

        Rectangle {
            width: wheel.spokeSpan
            height: wheel.rimWidth + wheel.outlineWidth * 2
            color: wheel.outlineColor
            antialiasing: true
            anchors.centerIn: parent
        }

        Rectangle {
            width: wheel.rimWidth + wheel.outlineWidth * 2
            height: wheel.spokeSpan / 2
            color: wheel.outlineColor
            antialiasing: true
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.verticalCenter
        }

        Rectangle {
            width: wheel.hubDiameter + wheel.outlineWidth * 2
            height: width
            radius: width / 2
            color: wheel.outlineColor
            antialiasing: true
            anchors.centerIn: parent
        }
    }

    // Pass 2: Seamless black steering wheel drawn in front of all outlines so
    // the spokes merge cleanly into the outer black rim and center hub while
    // leaving the interior cutouts completely transparent.
    Rectangle {
        id: rim
        anchors.fill: parent
        anchors.margins: wheel.outlineWidth
        radius: width / 2
        color: "transparent"
        border.width: wheel.rimWidth
        border.color: wheel.backgroundColor
        antialiasing: true
    }

    Rectangle {
        width: wheel.spokeSpan
        height: wheel.rimWidth
        color: wheel.backgroundColor
        antialiasing: true
        anchors.centerIn: parent
    }

    Rectangle {
        width: wheel.rimWidth
        height: wheel.spokeSpan / 2
        color: wheel.backgroundColor
        antialiasing: true
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.verticalCenter
    }

    Rectangle {
        width: wheel.hubDiameter
        height: width
        radius: width / 2
        color: wheel.backgroundColor
        antialiasing: true
        anchors.centerIn: parent
    }

    // Thin motorsport 12 o'clock center stripe across the top black rim
    Rectangle {
        width: Math.max(2, wheel.rimWidth * 0.38)
        height: wheel.rimWidth
        color: wheel.indicatorColor
        antialiasing: true
        anchors.top: rim.top
        anchors.horizontalCenter: parent.horizontalCenter
    }

    Label {
        id: label
        anchors.centerIn: parent
        color: "white"
        font.bold: true
        font.pointSize: (wheel.width / 14) > 4 ? (wheel.width / 14) : 4
        rotation: 0 - parent.rotation
    }
}
