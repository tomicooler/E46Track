import QtQuick
import QtQml

LateralGForm {
    property double g: 0

    label.text: qsTr("%1 g").arg(Number(g).toLocaleString(Qt.locale(), 'f', 2))

    onGChanged: {
        if (g < 0) {
            minusFraction = Math.min(Math.abs(g), 1.0);
            plusFraction = 0.0;
        } else if (g > 0) {
            minusFraction = 0.0;
            plusFraction = Math.min(g, 1.0);
        } else {
            minusFraction = 0.0;
            plusFraction = 0.0;
        }
    }
}
