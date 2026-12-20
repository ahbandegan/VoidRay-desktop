import QtQuick
import VoidRay

Rectangle {
    id: root
    property string iconName: ""
    property int buttonSize: 40
    property int iconSize: 20
    property color iconColor: StarRayTheme.textOnSurface
    property color containerColor: StarRayTheme.surface

    signal clicked()

    width: buttonSize
    height: buttonSize
    radius: buttonSize / 2
    color: mouseArea.containsMouse ? StarRayTheme.surfaceContainerHigh : containerColor
    border.width: 1
    border.color: StarRayTheme.outlineVariant

    Behavior on color { ColorAnimation { duration: StarRayTheme.animDuration } }

    MaterialIcon {
        anchors.centerIn: parent
        name: root.iconName
        iconSize: root.iconSize
        color: root.iconColor
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
