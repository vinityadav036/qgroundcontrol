import QtQuick

Item {
    id: overlayRoot
    anchors.fill: parent

    // Permanent center aiming crosshair
    Item {
        anchors.centerIn: parent
        width: 40
        height: 40
        z: 100 // Ensure it's above the AI detections

        // Horizontal line
        Rectangle {
            anchors.centerIn: parent
            width: parent.width
            height: 2
            color: Qt.rgba(1, 0, 0, 0.75) // Semi-transparent red
        }
        
        // Vertical line
        Rectangle {
            anchors.centerIn: parent
            width: 2
            height: parent.height
            color: Qt.rgba(1, 0, 0, 0.75) // Semi-transparent red
        }
        
        // Center dot
        Rectangle {
            anchors.centerIn: parent
            width: 4
            height: 4
            radius: 2
            color: Qt.rgba(0, 1, 0, 0.9) // Green center point
        }
    }

    Repeater {
        model: AIManager.detections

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
