import QtQuick
import QtQuick.Controls

Rectangle {
    id: rpmRoot
    property double multiplier: 0.0
    property alias label: label

    width: 200
    height: 14
    radius: height / 2
    color: Qt.rgba(0.220, 0.239, 0.278, 0.855)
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
                GradientStop { position: 0.0; color: "#F5B041" }
                GradientStop { position: 0.55; color: "#F39C12" }
                GradientStop { position: 0.82; color: "#EF6C00" }
                GradientStop { position: 1.0; color: "#E7222E" }
            }
        }
    }

    Label {
        id: label
        color: "#FFFFFF"
        style: Text.Outline
        styleColor: Qt.rgba(0.05, 0.06, 0.08, 0.90)
        font.bold: true
        font.pointSize: (parent.height / 2) > 4 ? (parent.height / 2) : 4
        anchors.centerIn: parent
    }
}
