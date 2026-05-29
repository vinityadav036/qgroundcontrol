import QtQuick
import QGroundControl.AI

Item {
    id: overlayRoot
    anchors.fill: parent

    Repeater {
        model: YOLODetector.detections

        Rectangle {
            property real normX: modelData.x
            property real normY: modelData.y
            property real normW: modelData.width
            property real normH: modelData.height

            x: normX * overlayRoot.width
            y: normY * overlayRoot.height
            width: normW * overlayRoot.width
            height: normH * overlayRoot.height

            color: "transparent"
            border.color: "#00FF00"
            border.width: 2

            Rectangle {
                id: labelBg
                x: -border.width
                y: -height - border.width
                width: labelText.width + 8
                height: labelText.height + 4
                color: "#00FF00"

                Text {
                    id: labelText
                    anchors.centerIn: parent
                    text: "Class " + modelData.classId + " (" + Math.round(modelData.confidence * 100) + "%)"
                    color: "black"
                    font.pixelSize: 12
                    font.bold: true
                }
            }
        }
    }
}
