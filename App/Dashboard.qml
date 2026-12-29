import QtQuick
import QtQuick.Controls.Material
import com.tomicooler.e46track 1.0

DashboardForm {
    property Model model
    property bool kmphDisabled
    property bool brakeVisible: true
    property bool yawVisible: true
    property bool latgVisible: true
    property bool slipAngleVisible: yawVisible
    property int elapsed

    latg.smallIndicatorColor: Material.color(Material.Amber, Material.Shade200)
    latg.mediumIndicatorColor: Material.color(Material.Orange, Material.Shade200)
    latg.highIndicatorColor: Material.color(Material.DeepOrange, Material.Shade200)

    rpm.smallIndicatorColor: latg.smallIndicatorColor
    rpm.mediumIndicatorColor: latg.mediumIndicatorColor
    rpm.highIndicatorColor: latg.highIndicatorColor

    brake.indicatorColor: Material.color(Material.DeepOrange, Material.Shade800)
    throttle.indicatorColor: Material.color(Material.Green, Material.Shade800)

    steeringWheel.indicatorColor: brake.indicatorColor

    slipAngle.optimalColor: Material.color(Material.Green, Material.Shade400)
    slipAngle.mildColor: Material.color(Material.Amber, Material.Shade300)
    slipAngle.highColor: Material.color(Material.Orange, Material.Shade400)
    slipAngle.excessiveColor: Material.color(Material.Red, Material.Shade500)

    Converter {
        id: converterBrake
        converted: model.brake
        Component.onCompleted: {
            set(-0.07, 105.0, 0.0, 1.0)
        }
    }

    Converter {
        id: converterThrottle
        converted: model.throttle
        Component.onCompleted: {
            set(0.75, 3.94, 0.0, 1.0)
        }
    }

    yaw.yaw: -1 * model.yaw
    yaw.visible: yawVisible
    steeringWheel.angle: -1 * model.steeringAngle
    brake.position: converterBrake.converted
    brake.visible: brakeVisible
    throttle.position: converterThrottle.converted
    kmphLabel.text: kmphDisabled ? new Date(elapsed).toLocaleString(Qt.locale(), "mm:ss.zzz") : qsTr("%1 km/h").arg(model.speed | 0)
    rpm.rpm: model.rpm
    latg.g: model.latg
    latg.visible: latgVisible
    slipAngle.visible: slipAngleVisible
    slipAngle.active: slipAngleVisible && model.speed >= 15.0
    slipAngle.angle: model.slipAngle
}
