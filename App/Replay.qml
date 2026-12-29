import QtQuick
import QtQuick.Dialogs
import com.tomicooler.e46track 1.0

ReplayForm {
    property int frameIndex: 0
    property double steeringRatio: 15.4

    onSteeringRatioChanged: {
        replaymodel.model.setSteeringRatio(steeringRatio);
    }

    InfoDialog {
        id: info
        anchors.fill: parent
    }

    FileDialog {
        id: dialog
        title: qsTr("Please choose a CSV file")
        currentFolder: replaymodel.directory()
        nameFilters: ["CSV files (*.csv)"]

        onAccepted: {
            replaymodel.loadUrl(dialog.selectedFile);
        }

        Component.onCompleted: {
            open();
        }
    }

    ReplayModel {
        id: replaymodel
        property string exportPath: "/tmp"

        Component.onCompleted: {
            replaymodel.model.setSteeringRatio(steeringRatio);
        }

        onModelChanged: {
            if (exportButton.checked) {
                dashboard.grabToImage(function(result) {
                    let filename = "%1.png".arg(String(frameIndex).padStart(10, '0'));
                    result.saveToFile(exportPath + "/" + filename);
                    replaymodel.currentFrameExported(filename);
                    frameIndex++;
                    replaymodel.next();
                });
            }
        }

        onIndexChanged: {
            if (replaymodel.index >= (replaymodel.size - 1)) {
                playPauseButton.checked = false;
            }

            slider.value = replaymodel.index;
        }

        onError: function(message) {
            info.displayDialog(qsTr("error"), message);
        }
    }

    slider.to: replaymodel.size - 1
    slider.onValueChanged: replaymodel.index = slider.value
    position.text: replaymodel.index + 1
    size.text: replaymodel.size

    timestampLabel.text: new Date(replaymodel.model.timestamp).toLocaleString(Qt.locale(), "MM-dd hh:mm:ss")

    prevButton.onClicked: replaymodel.prev()
    prevButton.enabled: replaymodel.index >= 1 && !exportButton.checked
    playPauseButton.onClicked: replaymodel.playPause()
    playPauseButton.enabled: nextButton.enabled
    nextButton.onClicked: replaymodel.next()
    nextButton.enabled: replaymodel.index < (replaymodel.size - 1) && !exportButton.checked

    exportButton.onClicked: {
        replaymodel.exportPath = replaymodel.exportDirectory();
        replaymodel.writeFFmpegHelper();
        frameIndex = 0;
        replaymodel.index = replaymodel.index > 1 ? replaymodel.index - 1 : 0;
        replaymodel.next();
    }

    dashboard.kmphDisabled: !replaymodel.hasSpeed
    dashboard.kmphLabel.visible: !dashboard.kmphDisabled || !exportButton.checked
    dashboard.brakeVisible: replaymodel.hasBrake
    dashboard.yawVisible: replaymodel.hasYaw
    dashboard.latgVisible: replaymodel.hasLatg
    dashboard.slipAngleVisible: replaymodel.hasYaw
    dashboard.model: replaymodel.model
    dashboard.width: Number(dashWidth.text)
}
