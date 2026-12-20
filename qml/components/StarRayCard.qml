import QtQuick
import VoidRay

Rectangle {
    id: root
    property bool highlighted: false
    property bool clickable: false
    property color containerColor: highlighted ? StarRayTheme.surfaceContainer : StarRayTheme.surface
    property color customBorderColor: highlighted ? StarRayTheme.primary : StarRayTheme.outlineVariant
    property int cornerRadius: StarRayTheme.radiusMd

    signal clicked()

    radius: cornerRadius
    color: (clickable && mouseArea.containsMouse)
        ? Qt.lighter(containerColor, 1.12)
        : containerColor
    border.width: 1
    border.color: customBorderColor

    Behavior on color { ColorAnimation { duration: StarRayTheme.animDuration } }
    Behavior on border.color { ColorAnimation { duration: StarRayTheme.animDuration } }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        enabled: root.clickable
        hoverEnabled: root.clickable
        cursorShape: root.clickable ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: root.clicked()
        z: -1
    }
}
