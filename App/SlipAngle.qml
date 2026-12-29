import QtQuick
import QtQml

// Displays the understeer / oversteer slip angle (Delta_alpha = alpha_f - alpha_r):
//   Negative (-) -> OVERSTEER (left-aligned, rear axle slipping more)
//   Positive (+) -> UNDERSTEER (right-aligned, front axle slipping more)
// Color scale by |angle|:
//   <= 2.0 deg : green  (optimal / neutral balance)
//   <= 4.0 deg : yellow/amber (mild slip)
//   <= 7.0 deg : orange (heavy slip)
//    > 7.0 deg : red    (excessive scrub / slide)
SlipAngleForm {
    property double angle: 0.0
    property bool active: false

    property color optimalColor: "#2E7D32"
    property color mildColor: "#F9A825"
    property color highColor: "#F57C00"
    property color excessiveColor: "#D32F2F"
    property color inactiveColor: "#888888"

    function updateDisplay() {
        if (!active) {
            valueLabel.text = qsTr("--");
            valueLabel.color = inactiveColor;
            oversteerLabel.visible = false;
            understeerLabel.visible = false;
            return;
        }

        let absAngle = Math.abs(angle);
        let activeColor = optimalColor;
        if (absAngle <= 2.0) {
            activeColor = optimalColor;
        } else if (absAngle <= 4.0) {
            activeColor = mildColor;
        } else if (absAngle <= 7.0) {
            activeColor = highColor;
        } else {
            activeColor = excessiveColor;
        }

        valueLabel.text = qsTr("%1°").arg(Number(absAngle).toLocaleString(Qt.locale(), 'f', 1));
        valueLabel.color = activeColor;

        oversteerLabel.color = activeColor;
        oversteerLabel.visible = angle <= -0.1;

        understeerLabel.color = activeColor;
        understeerLabel.visible = angle >= 0.1;
    }

    onAngleChanged: updateDisplay()
    onActiveChanged: updateDisplay()
    Component.onCompleted: updateDisplay()
}
