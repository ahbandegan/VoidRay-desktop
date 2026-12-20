import QtQuick
import VoidRay

Rectangle {
    id: root
    property string protocol: ""
    property string displayText: ""

    readonly property color bgColor: {
        if (protocol === "VLESS") return StarRayTheme.primaryContainer
        if (protocol === "VMESS") return StarRayTheme.secondaryContainer
        if (protocol === "HYSTERIA2" || protocol === "TUIC") return StarRayTheme.successContainer
        return StarRayTheme.surfaceContainerHigh
    }

    readonly property color fgColor: {
        if (protocol === "VLESS") return StarRayTheme.textOnPrimaryContainer
        if (protocol === "VMESS") return StarRayTheme.textOnSecondaryContainer
        if (protocol === "HYSTERIA2" || protocol === "TUIC") return StarRayTheme.textOnSuccessContainer
        return StarRayTheme.textOnSurface
    }

    height: lbl.implicitHeight + 6
    width: lbl.implicitWidth + 16
    radius: height / 2
    color: bgColor

    Text {
        id: lbl
        anchors.centerIn: parent
        text: root.displayText
        font.family: StarRayTheme.fontSans
        font.pixelSize: 11
        font.weight: Font.Medium
        color: root.fgColor
    }
}
