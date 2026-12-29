import QtQuick
import QtQuick.Controls

Rectangle {
    id: rpmRoot
    property double multiplier: 0.0
    property alias label: label

    width: 200
    height: 14
    radius: height / 2
    color: Qt.rgba(0.86, 0.88, 0.90, 0.78)
    clip: true

    Item {
        id: fillClip
        x: 0
        y: 0
        width: rpmRoot.width * Math.max(0.0, Math.min(1.0, rpmRoot.multiplier))
        height: rpmRoot.height
        clip: true

        Rectangle {
            width: rpmRoot.width
            height: rpmRoot.height
            radius: rpmRoot.radius
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#FFE082" }
                GradientStop { position: 0.55; color: "#FFB74D" }
                GradientStop { position: 0.82; color: "#FF7043" }
                GradientStop { position: 1.0; color: "#E7222E" }
            }
        }
    }

    Label {
        id: label
        font.bold: true
        font.pointSize: (parent.height / 2) > 4 ? (parent.height / 2) : 4
        anchors.centerIn: parent
    }
}
