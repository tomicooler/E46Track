import QtQuick
import QtQuick.Controls.Material
import com.tomicooler.e46track 1.0

DashboardForm {
    property Model model
    property TelemetryHistory history
    property bool kmphDisabled
    property bool hideSpeedWhenDisabled: false
    property bool brakeVisible: true
    property bool yawVisible: true
    property bool latgVisible: true
    property bool slipAngleVisible: yawVisible
    property int elapsed

    brake.indicatorColor: "#E7222E"
    throttle.indicatorColor: "#1C57B8"

    steeringWheel.indicatorColor: brake.indicatorColor

    slipAngle.optimalColor: Material.color(Material.Green, Material.Shade700)
    slipAngle.mildColor: Material.color(Material.Amber, Material.Shade800)
    slipAngle.highColor: Material.color(Material.Orange, Material.Shade800)
    slipAngle.excessiveColor: Material.color(Material.Red, Material.Shade700)

    Converter {
        id: converterBrake
        converted: model ? model.brake : 0.0
        Component.onCompleted: {
            set(-0.07, 105.0, 0.0, 1.0)
        }
    }

    Converter {
        id: converterThrottle
        converted: model ? model.throttle : 0.75
        Component.onCompleted: {
            set(0.75, 3.94, 0.0, 1.0)
        }
    }

    yaw.yaw: -1 * (model ? model.yaw : 0.0)
    yaw.visible: yawVisible
    steeringWheel.angle: -1 * (model ? model.steeringAngle : 0.0)
    brake.position: converterBrake.converted
    brake.visible: brakeVisible
    throttle.position: converterThrottle.converted
    rpm.rpm: model ? model.rpm : 0.0
    latg.g: model ? model.latg : 0.0
    latg.visible: latgVisible
    slipAngle.visible: slipAngleVisible
    slipAngle.active: slipAngleVisible && model && model.speed >= 15.0
    slipAngle.angle: model ? model.slipAngle : 0.0

    speedPill.visible: !chartVisible && (!kmphDisabled || !hideSpeedWhenDisabled)
    speedLabel.text: kmphDisabled
        ? new Date(elapsed).toLocaleString(Qt.locale(), "mm:ss.zzz")
        : qsTr("%1 km/h").arg((model ? model.speed : 0) | 0)

    telemetryChart.history: history
    telemetryChart.showSpeed: !kmphDisabled
    telemetryChart.showThrottle: true
    telemetryChart.showBrake: brakeVisible
}
