import QtQuick
import VoidRay

Rectangle {
    id: root
    property string state: "disconnected"

    readonly property color bgColor: {
        if (state === "connected") return StarRayTheme.successContainer
        if (state === "connecting" || state === "preparing" || state === "reconnecting") return StarRayTheme.primaryContainer
        if (state === "error") return StarRayTheme.errorContainer
        return StarRayTheme.surfaceContainerHigh
    }

    readonly property color fgColor: {
        if (state === "connected") return StarRayTheme.textOnSuccessContainer
        if (state === "connecting" || state === "preparing" || state === "reconnecting") return StarRayTheme.textOnPrimaryContainer
        if (state === "error") return StarRayTheme.textOnErrorContainer
        return StarRayTheme.textOnSurfaceVariant
    }

    readonly property string iconName: {
        if (state === "connected") return "verified_user"
        if (state === "connecting" || state === "preparing" || state === "reconnecting" || state === "disconnecting") return "sync"
        if (state === "error") return "error_outline"
        return "gpp_maybe"
    }

    readonly property string labelText: {
        if (state === "connected") return "Connected"
        if (state === "connecting" || state === "preparing") return "Connecting"
        if (state === "reconnecting") return "Reconnecting"
        if (state === "disconnecting") return "Disconnecting"
        if (state === "error") return "Error"
        return "Disconnected"
    }

    height: row.implicitHeight + 12
    width: row.implicitWidth + 24
    radius: height / 2
    color: bgColor

    Behavior on color { ColorAnimation { duration: StarRayTheme.animDuration } }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 5

        MaterialIcon {
            anchors.verticalCenter: parent.verticalCenter
            name: root.iconName
            iconSize: 16
            color: root.fgColor
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.labelText
            font.family: StarRayTheme.fontSans
            font.pixelSize: 12
            font.weight: Font.Medium
            color: root.fgColor
        }
    }
}
