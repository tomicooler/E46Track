import QtQuick
import QtQuick.Controls
import com.tomicooler.e46track 1.0

Rectangle {
    id: root

    property alias yaw: yawItem
    property alias steeringWheel: steeringWheelItem
    property alias brake: brakeItem
    property alias throttle: throttleItem
    property alias rpm: rpmItem
    property alias latg: latgItem
    property alias slipAngle: slipAngleItem
    property alias speedPill: speedPillItem
    property alias speedLabel: speedLabelItem
    property alias telemetryChart: telemetryChartItem
    property bool chartVisible: true
    property bool horizontalLayout: false
    readonly property bool sideBySide: chartVisible && horizontalLayout
    readonly property double sideGap: 12
    readonly property double sideGaugeSize: Math.max(80, Math.min(height, (width - sideGap - 16) * 0.48))
    readonly property double sideChartW: Math.max(100, Math.min(width - sideGaugeSize - sideGap - 16, sideGaugeSize * 1.15))
    readonly property double sideGroupLeft: (width - (sideChartW + sideGap + sideGaugeSize)) * 0.5
    readonly property double clusterTopInGauge: yawItem.visible ? yawItem.y : Math.min(throttleItem.y, steeringWheelItem.y)
    readonly property double clusterBottomInGauge: slipAngleItem.visible
        ? (slipAngleItem.y + slipAngleItem.height)
        : (latgItem.visible ? (latgItem.y + latgItem.height) : (rpmItem.y + rpmItem.height))
    color: "transparent"

    TelemetryChart {
        id: telemetryChartItem
        visible: root.chartVisible
        x: root.sideBySide ? root.sideGroupLeft : (root.width - width) * 0.5
        y: root.sideBySide ? (gaugeArea.y + root.clusterTopInGauge) : 6
        width: root.sideBySide ? root.sideChartW : rpmItem.width
        height: !root.chartVisible
            ? 0
            : (root.sideBySide
                ? Math.max(60, root.clusterBottomInGauge - root.clusterTopInGauge)
                : Math.max(76, root.height * 0.30))
    }

    Item {
        id: gaugeArea
        property int minSize: width > height ? height : width
        x: root.sideBySide ? (root.sideGroupLeft + root.sideChartW + root.sideGap) : 0
        y: root.sideBySide
            ? (root.height - height) * 0.5
            : (root.chartVisible ? (telemetryChartItem.y + telemetryChartItem.height) : 0)
        width: root.sideBySide ? root.sideGaugeSize : root.width
        height: root.sideBySide
            ? root.sideGaugeSize
            : (root.chartVisible ? Math.max(60, root.height - (telemetryChartItem.y + telemetryChartItem.height)) : root.height)

        Yaw {
            id: yawItem
            anchors.horizontalCenter: steeringWheelItem.horizontalCenter
            anchors.verticalCenter: steeringWheelItem.verticalCenter
            width: steeringWheelItem.width * 1.92
            height: steeringWheelItem.height * 1.92
        }

        ArcPedal {
            id: brakeItem
            anchors.horizontalCenter: steeringWheelItem.horizontalCenter
            anchors.verticalCenter: steeringWheelItem.verticalCenter
            width: steeringWheelItem.width * 1.54
            height: steeringWheelItem.height * 1.54
            startAngle: 225
            spanAngle: -90
        }

        ArcPedal {
            id: throttleItem
            anchors.horizontalCenter: steeringWheelItem.horizontalCenter
            anchors.verticalCenter: steeringWheelItem.verticalCenter
            width: steeringWheelItem.width * 1.54
            height: steeringWheelItem.height * 1.54
            startAngle: -45
            spanAngle: 90
        }

        SteeringWheel {
            id: steeringWheelItem
            width: gaugeArea.minSize * 0.39
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: root.chartVisible ? -width * 0.14 : -width * 0.22
            antialiasing: true
            smooth: true
        }

        Rpm {
            id: rpmItem
            width: steeringWheelItem.width * 2
            height: steeringWheelItem.width * 0.13
            anchors.horizontalCenter: steeringWheelItem.horizontalCenter
            anchors.top: steeringWheelItem.bottom
            anchors.topMargin: steeringWheelItem.height * 0.22
        }

        LateralG {
            id: latgItem
            width: rpmItem.width
            height: rpmItem.height
            anchors.horizontalCenter: rpmItem.horizontalCenter
            anchors.top: rpmItem.bottom
            anchors.topMargin: rpmItem.height * 0.4
        }

        SlipAngle {
            id: slipAngleItem
            width: latgItem.width
            height: latgItem.height
            anchors.horizontalCenter: latgItem.horizontalCenter
            anchors.top: latgItem.visible ? latgItem.bottom : rpmItem.bottom
            anchors.topMargin: latgItem.height * 0.35
        }

        Rectangle {
            id: speedPillItem
            visible: !root.chartVisible
            anchors.horizontalCenter: rpmItem.horizontalCenter
            anchors.top: slipAngleItem.visible ? slipAngleItem.bottom : (latgItem.visible ? latgItem.bottom : rpmItem.bottom)
            anchors.topMargin: rpmItem.height * 0.45
            width: speedLabelItem.implicitWidth + 20
            height: speedLabelItem.implicitHeight + 8
            radius: height / 2
            color: Qt.rgba(0.220, 0.239, 0.278, 0.855)

            Label {
                id: speedLabelItem
                anchors.centerIn: parent
                font.bold: true
                font.pointSize: (gaugeArea.minSize / 26) > 6 ? (gaugeArea.minSize / 26) : 6
                color: "#29B6F6"
                text: qsTr("0 km/h")
            }
        }
    }
}
