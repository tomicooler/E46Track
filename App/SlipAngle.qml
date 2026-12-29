import QtQuick
import QtQml

// Displays the understeer / oversteer slip angle (Delta_alpha = alpha_f - alpha_r):
//   Positive (+) -> Understeer (bar grows right, labeled "US")
//   Negative (-) -> Oversteer  (bar grows left,  labeled "OS")
// Color scale by |angle| (full scale = +/-10 deg):
//   <= 2.0 deg : green  (optimal / neutral balance)
//   <= 4.0 deg : yellow (mild slip)
//   <= 7.0 deg : orange (heavy slip)
//    > 7.0 deg : red    (excessive scrub / slide)
SlipAngleForm {
    property double angle: 0.0
    property bool active: false
    property double maxAngle: 10.0

    property color optimalColor: indicatorColor
    property color mildColor: indicatorColor
    property color highColor: indicatorColor
    property color excessiveColor: indicatorColor

    function updateDisplay() {
        if (!active) {
            minusMultiplier = 1.0;
            plusMultiplier = 0.0;
            indicatorColor = optimalColor;
            label.text = qsTr("Slip: --");
            return;
        }

        var normalized = Math.min(Math.abs(angle) / maxAngle, 1.0);
        if (angle < 0) {
            minusMultiplier = 1.0 - normalized;
            plusMultiplier = 0.0;
        } else if (angle > 0) {
            minusMultiplier = 1.0;
            plusMultiplier = normalized;
        } else {
            minusMultiplier = 1.0;
            plusMultiplier = 0.0;
        }

        var absAngle = Math.abs(angle);
        if (absAngle <= 2.0) {
            indicatorColor = optimalColor;
        } else if (absAngle <= 4.0) {
            indicatorColor = mildColor;
        } else if (absAngle <= 7.0) {
            indicatorColor = highColor;
        } else {
            indicatorColor = excessiveColor;
        }

        var formatted = Number(absAngle).toLocaleString(Qt.locale(), 'f', 1);
        if (absAngle < 0.1) {
            label.text = qsTr("0.0°");
        } else if (angle > 0) {
            label.text = qsTr("%1° US").arg(formatted);
        } else {
            label.text = qsTr("%1° OS").arg(formatted);
        }
    }

    onAngleChanged: updateDisplay()
    onActiveChanged: updateDisplay()
    Component.onCompleted: updateDisplay()
}
