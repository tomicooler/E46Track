import QtQuick
import com.tomicooler.e46track 1.0

ConfigurationForm {
    property Facade facade

    throttleAndRPMFrequency.onValueChanged: facade.setThrottleAndRPMFrequency(throttleAndRPMFrequency.value)
    speedFrequency.onValueChanged: facade.setSpeedFrequency(speedFrequency.value)
    dscOffsetsFrequency.onValueChanged: facade.setDscOffsetsFrequency(dscOffsetsFrequency.value)
    dscSteeringAngleFrequency.onValueChanged: facade.setDscSteeringAngleFrequency(dscSteeringAngleFrequency.value)
    dscBrakeYawLatgFrequency.onValueChanged: facade.setDscBrakeYawLatgFrequency(dscBrakeYawLatgFrequency.value)
    requestDelay.onValueChanged: facade.setDelay(requestDelay.value)
    requestDelayLabel.text: qsTr("Request delay (%1 ms)").arg(facade.delay)
    responseTimeout.onValueChanged: facade.setResponseTimeoutMs(responseTimeout.value)
    responseTimeoutLabel.text: qsTr("Response timeout (%1 ms)").arg(facade.responseTimeoutMs)

    Component.onCompleted: {
        throttleAndRPMFrequency.value = facade.throttleAndRPMFrequency;
        speedFrequency.value = facade.speedFrequency;
        dscOffsetsFrequency.value = facade.dscOffsetsFrequency;
        dscSteeringAngleFrequency.value = facade.dscSteeringAngleFrequency;
        dscBrakeYawLatgFrequency.value = facade.dscBrakeYawLatgFrequency;
        requestDelay.value = facade.delay;
        responseTimeout.value = facade.responseTimeoutMs;
    }
}
