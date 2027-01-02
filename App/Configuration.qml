import QtQuick
import com.tomicooler.e46track 1.0

ConfigurationForm {
    property Facade facade
    property bool initializing: true
    readonly property var rackPresetRatios: [15.4, 14.5, 13.7, 13.1, 11.5]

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

    function formatRatio(value) {
        return qsTr("%1:1").arg((value / 10.0).toFixed(1));
    }

    function parseRatio(text) {
        var cleaned = text.replace(/:1/gi, "").replace(",", ".").trim();
        var parsed = parseFloat(cleaned);
        return isNaN(parsed) ? 154 : Math.round(parsed * 10.0);
    }

    function syncRackPreset(ratio) {
        for (let i = 0; i < rackPresetRatios.length; ++i) {
            if (Math.abs(rackPresetRatios[i] - ratio) < 0.05) {
                steeringRackPreset.currentIndex = i;
                return;
            }
        }
        steeringRackPreset.currentIndex = rackPresetRatios.length; // Custom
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
    steeringRatio.textFromValue: formatRatio
    steeringRatio.valueFromText: parseRatio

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
    steeringRackPreset.onActivated: function(idx) {
        if (idx >= 0 && idx < rackPresetRatios.length) {
            steeringRatio.value = Math.round(rackPresetRatios[idx] * 10.0);
        }
    }
    steeringRatio.onValueChanged: {
        if (!initializing && facade && facade.model) {
            let r = steeringRatio.value / 10.0;
            facade.model.setSteeringRatio(r);
            syncRackPreset(r);
        }
    }

    presetAllButton.onClicked: applyValues(1, 0, 1, 1, 20)
    presetDmeOnlyButton.onClicked: applyValues(1, 0, 0, 0, 0)

    ptCanInertialSource.onActivated: function(idx) {
        if (!initializing && facade) {
            facade.setPtCanInertialSource(idx);
        }
    }

    imuMountOrientation.enabled: facade
        ? (facade.imuAvailable && ptCanInertialSource.currentIndex === Facade.InertialPhoneImu)
        : false
    imuMountOrientation.onActivated: function(idx) {
        if (!initializing && facade) {
            facade.setImuMountOrientation(idx);
        }
    }

    calibrateImuButton.enabled: facade
        ? (facade.imuAvailable && ptCanInertialSource.currentIndex === Facade.InertialPhoneImu && !facade.imuCalibrating)
        : false
    calibrateImuButton.onClicked: {
        if (facade) {
            facade.calibrateImu();
        }
    }

    imuStatusLabel.text: ptCanInertialSource.currentIndex === Facade.InertialOff
        ? qsTr("Yaw rate, lateral G, and slip angle are disabled in PT-CAN mode.")
        : ptCanInertialSource.currentIndex === Facade.InertialMk60Can
        ? qsTr("Reads 10-bit lateral G (B0..B1) and yaw rate (B4..B5) from MK60 PT-CAN frame 0x1F3 (no phone calibration needed).")
        : !facade || !facade.imuAvailable
        ? qsTr("No gyroscope / accelerometer detected on this device.")
        : facade.imuCalibrating
        ? qsTr("Calibrating — keep car stationary (~0.5 s)...")
        : facade.imuCalibrated
        ? qsTr("Calibrated (tap while parked to re-zero tilt & gyro bias).")
        : qsTr("Not yet calibrated (auto-calibrates on PT-CAN connect).")

    Component.onCompleted: {
        if (facade) {
            throttleAndRPMFrequency.value = facade.throttleAndRPMFrequency;
            speedFrequency.value = facade.speedFrequency;
            dscOffsetsFrequency.value = facade.dscOffsetsFrequency;
            dscSteeringAngleFrequency.value = facade.dscSteeringAngleFrequency;
            dscBrakeYawLatgFrequency.value = facade.dscBrakeYawLatgFrequency;
            requestDelay.value = facade.delay;
            responseTimeout.value = facade.responseTimeoutMs;
            ptCanInertialSource.currentIndex = facade.ptCanInertialSource;
            imuMountOrientation.currentIndex = facade.imuMountOrientation;
            if (facade.model) {
                steeringRatio.value = Math.round(facade.model.steeringRatio * 10.0);
                syncRackPreset(facade.model.steeringRatio);
            }
        }
        initializing = false;
    }
}
