import QtQuick
import com.tomicooler.e46track 1.0

ConfigurationForm {
    property Facade facade
    property bool initializing: true

    function formatFrequency(value) {
        return value === 0 ? qsTr("Off") : String(value);
    }

    function parseFrequency(text) {
        var trimmed = text.trim().toLowerCase();
        if (trimmed === "" || trimmed === "off")
            return 0;
        var parsed = parseInt(trimmed, 10);
        return isNaN(parsed) ? 0 : parsed;
    }

    function formatMs(value) {
        return qsTr("%1 ms").arg(value);
    }

    function parseMs(text) {
        var cleaned = text.replace(/ms/gi, "").trim();
        var parsed = parseInt(cleaned, 10);
        return isNaN(parsed) ? 0 : parsed;
    }

    function applyValues(rpm, speed, steering, brake, offsets) {
        throttleAndRPMFrequency.value = rpm;
        speedFrequency.value = speed;
        dscSteeringAngleFrequency.value = steering;
        dscBrakeYawLatgFrequency.value = brake;
        dscOffsetsFrequency.value = offsets;
    }

    throttleAndRPMFrequency.textFromValue: formatFrequency
    throttleAndRPMFrequency.valueFromText: parseFrequency
    speedFrequency.textFromValue: formatFrequency
    speedFrequency.valueFromText: parseFrequency
    dscOffsetsFrequency.textFromValue: formatFrequency
    dscOffsetsFrequency.valueFromText: parseFrequency
    dscSteeringAngleFrequency.textFromValue: formatFrequency
    dscSteeringAngleFrequency.valueFromText: parseFrequency
    dscBrakeYawLatgFrequency.textFromValue: formatFrequency
    dscBrakeYawLatgFrequency.valueFromText: parseFrequency

    requestDelay.textFromValue: formatMs
    requestDelay.valueFromText: parseMs
    responseTimeout.textFromValue: formatMs
    responseTimeout.valueFromText: parseMs

    throttleAndRPMFrequency.onValueChanged: {
        if (!initializing && facade)
            facade.setThrottleAndRPMFrequency(throttleAndRPMFrequency.value);
    }
    speedFrequency.onValueChanged: {
        if (!initializing && facade)
            facade.setSpeedFrequency(speedFrequency.value);
    }
    dscOffsetsFrequency.onValueChanged: {
        if (!initializing && facade)
            facade.setDscOffsetsFrequency(dscOffsetsFrequency.value);
    }
    dscSteeringAngleFrequency.onValueChanged: {
        if (!initializing && facade)
            facade.setDscSteeringAngleFrequency(dscSteeringAngleFrequency.value);
    }
    dscBrakeYawLatgFrequency.onValueChanged: {
        if (!initializing && facade)
            facade.setDscBrakeYawLatgFrequency(dscBrakeYawLatgFrequency.value);
    }
    requestDelay.onValueChanged: {
        if (!initializing && facade)
            facade.setDelay(requestDelay.value);
    }
    responseTimeout.onValueChanged: {
        if (!initializing && facade)
            facade.setResponseTimeoutMs(responseTimeout.value);
    }

    presetAllButton.onClicked: applyValues(1, 0, 1, 1, 20)
    presetDmeOnlyButton.onClicked: applyValues(1, 0, 0, 0, 0)

    Component.onCompleted: {
        if (facade) {
            throttleAndRPMFrequency.value = facade.throttleAndRPMFrequency;
            speedFrequency.value = facade.speedFrequency;
            dscOffsetsFrequency.value = facade.dscOffsetsFrequency;
            dscSteeringAngleFrequency.value = facade.dscSteeringAngleFrequency;
            dscBrakeYawLatgFrequency.value = facade.dscBrakeYawLatgFrequency;
            requestDelay.value = facade.delay;
            responseTimeout.value = facade.responseTimeoutMs;
        }
        initializing = false;
    }
}
