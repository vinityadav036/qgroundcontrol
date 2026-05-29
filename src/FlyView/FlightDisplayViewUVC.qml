import QtQuick
import QtMultimedia

import QGroundControl

Rectangle {
    id:                 _root
    width:              parent.width
    height:             parent.height
    implicitWidth:      videoOutput.implicitWidth
    implicitHeight:     videoOutput.implicitHeight   
    color:              Qt.rgba(0,0,0,0.75)
    clip:               true
    anchors.centerIn:   parent
    visible:            _videoManager.isUvc
    layer.enabled:      true

    property var _videoManager: QGroundControl.videoManager

    function adjustAspectRatio() {
        //-- Set aspect ratio
        var resolution = camera.cameraFormat.resolution
        if (resolution.height > 0 && resolution.width > 0) {
            var aspectRatio = resolution.width / resolution.height
            _root.height = parent.height * aspectRatio
        }
    }

    MediaDevices {
        id: mediaDevices

        function findCameraDevice(cameraId) {
            var videoInputs = mediaDevices.videoInputs
            for (var i = 0; i < videoInputs.length; i++) {
                if (videoInputs[i].description === cameraId) {
                    return videoInputs[i]
                }
            }
            return mediaDevices.defaultVideoInput
        }
    }

    CaptureSession {
        id:     captureSession
        camera: Camera {
            id:             camera
            cameraDevice:   mediaDevices.findCameraDevice(_videoManager.uvcVideoSourceID)
            active:         _videoManager.isUvc

            onCameraDeviceChanged: {
                if (active) {
                    adjustAspectRatio()
                }
            }

            onActiveChanged: {
                if (active) {
                    adjustAspectRatio()
                }
            }
        }
        videoOutput: videoOutput
    }

    VideoOutput {
        id:             videoOutput
        anchors.fill:   parent
        fillMode:       VideoOutput.PreserveAspectCrop

        Component.onCompleted: {
            if (AIManager && videoOutput.videoSink) {
                AIManager.attachVideoSink(videoOutput.videoSink)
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
