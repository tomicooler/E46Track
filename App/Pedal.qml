import QtQuick

PedalForm {
    property double position: 0.0
    positionIndicator.height: Math.max(Math.min(position, 0.0), position) * height
}
