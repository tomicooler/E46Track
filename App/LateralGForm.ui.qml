import QtQuick
import QtQuick.Controls

Rectangle {
    id: latgRoot
    property double minusFraction: 0.0
    property double plusFraction: 0.0
    property alias label: label

    width: 200
    height: 14
    radius: height / 2
    color: Qt.rgba(0.220, 0.239, 0.278, 0.855)
    clip: true

    // Left half fill (g < 0), expanding left from center
    Item {
        id: leftClip
        property double halfWidth: latgRoot.width * 0.5
        property double fillW: halfWidth * Math.max(0.0, Math.min(1.0, latgRoot.minusFraction))
        x: halfWidth - fillW
        y: 0
        width: fillW
        height: latgRoot.height
        clip: true

        Rectangle {
            x: -leftClip.x
            y: 0
            width: latgRoot.width
            height: latgRoot.height
            radius: latgRoot.radius
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#E7222E" }
                GradientStop { position: 0.2; color: "#EF6C00" }
                GradientStop { position: 0.5; color: "#F5B041" }
                GradientStop { position: 0.8; color: "#EF6C00" }
                GradientStop { position: 1.0; color: "#E7222E" }
            }
        }
    }

    // Right half fill (g > 0), expanding right from center
    Item {
        id: rightClip
        property double halfWidth: latgRoot.width * 0.5
        property double fillW: halfWidth * Math.max(0.0, Math.min(1.0, latgRoot.plusFraction))
        x: halfWidth
        y: 0
        width: fillW
        height: latgRoot.height
        clip: true

        Rectangle {
            x: -rightClip.x
            y: 0
            width: latgRoot.width
            height: latgRoot.height
            radius: latgRoot.radius
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#E7222E" }
                GradientStop { position: 0.2; color: "#EF6C00" }
                GradientStop { position: 0.5; color: "#F5B041" }
                GradientStop { position: 0.8; color: "#EF6C00" }
                GradientStop { position: 1.0; color: "#E7222E" }
            }
        }
    }

    Label {
        id: label
        anchors.centerIn: parent
        color: "#FFFFFF"
        style: Text.Outline
        styleColor: Qt.rgba(0.05, 0.06, 0.08, 0.90)
        font.bold: true
        font.pointSize: (parent.height / 2) > 4 ? (parent.height / 2) : 4
    }
}
