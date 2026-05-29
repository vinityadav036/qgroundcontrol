import QtQuick
import QtMultimedia

import QGroundControl

Item {
    id: rootItem
    width: parent ? parent.width : 0
    height: parent ? parent.height : 0
    layer.enabled: true

    VideoOutput {
        id: videoOutput
        objectName: "videoContent"
        anchors.fill: parent

        // Do NOT set `orientation` here — VideoOutput composes orientation on top of the
        // QVideoFrame's own rotation()/mirrored() metadata that GstAppSinkAdapter forwards from
        // GstVideoOrientationMeta. Setting it would double-rotate any stream with orientation tags.

        // videoFit enum: 0=Fit Width, 1=Fit Height, 2=Fill, 3=No Crop. The container
        // handles fit-width/fit-height sizing; only Fill needs the cropping fillMode.
        fillMode: QGroundControl.settingsManager.videoSettings.videoFit.rawValue === 2
                  ? VideoOutput.PreserveAspectCrop
                  : VideoOutput.PreserveAspectFit

        Connections {
            target: QGroundControl.videoManager
            function onImageFileChanged(filename) {
                videoOutput.grabToImage(function(result) {
                    if (!result.saveToFile(filename)) {
                        console.error('Error capturing video frame');
                    }
                });
            }
        }
    }

    AIDetectionOverlay {
        anchors.fill: parent
    }

    // --- Guaranteed Android & Linux Overlay Test ---
    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(1, 0, 0, 0.25) // Semi-transparent red (25% opacity) to verify overlay composition
        z: 999999
    }

    // Very large bright lime green center crosshair (120x120) as requested
    Item {
        anchors.centerIn: parent
        width: 120
        height: 120
        z: 999999

        // Horizontal line
        Rectangle {
            anchors.centerIn: parent
            width: parent.width
            height: 4
            color: "lime"
        }

        // Vertical line
        Rectangle {
            anchors.centerIn: parent
            width: 4
            height: parent.height
            color: "lime"
        }

        // Center dot
        Rectangle {
            anchors.centerIn: parent
            width: 8
            height: 8
            radius: 4
            color: "red"
        }
    }
}
