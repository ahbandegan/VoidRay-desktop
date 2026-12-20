import QtQuick
import VoidRay

Item {
    id: root
    property bool checked: false
    signal toggled(bool checked)

    width: 48
    height: 28

    // Off track
    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: StarRayTheme.surfaceContainerHigh
        border.width: 1
        border.color: StarRayTheme.outline
        visible: !root.checked
    }

    // On track (StarRay cyan -> blue horizontal gradient)
    Rectangle {
        anchors.fill: parent
        radius: height / 2
        visible: root.checked
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: StarRayTheme.primary }
            GradientStop { position: 1.0; color: StarRayTheme.secondary }
        }
    }

    // Thumb
    Rectangle {
        width: 20
        height: 20
        radius: 10
        anchors.verticalCenter: parent.verticalCenter
        x: root.checked ? 24 : 4
        color: root.checked ? StarRayTheme.textOnSurface : StarRayTheme.textOnSurfaceVariant

        Behavior on x { NumberAnimation { duration: StarRayTheme.animDuration; easing.type: Easing.OutCubic } }
        Behavior on color { ColorAnimation { duration: StarRayTheme.animDuration } }
    }

    MouseArea {
        anchors.fill: parent
        enabled: root.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: root.toggled(!root.checked)
    }
}
