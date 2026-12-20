import QtQuick
import VoidRay

Rectangle {
    id: root
    property string message: ""
    property bool shown: false

    function show(msg) {
        message = msg
        shown = true
        hideTimer.restart()
    }

    height: lbl.implicitHeight + 18
    width: Math.min(parent ? parent.width - 32 : 360, lbl.implicitWidth + 32)
    radius: StarRayTheme.radiusDefault
    color: StarRayTheme.surfaceContainerHigh
    border.width: 1
    border.color: StarRayTheme.outline
    opacity: shown ? 1.0 : 0.0
    visible: opacity > 0.01

    Behavior on opacity { NumberAnimation { duration: 180 } }

    Text {
        id: lbl
        anchors.centerIn: parent
        width: Math.min(implicitWidth, root.width - 28)
        text: root.message
        font.family: StarRayTheme.fontSans
        font.pixelSize: 13
        font.weight: Font.Medium
        color: StarRayTheme.textOnSurface
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
    }

    Timer {
        id: hideTimer
        interval: 2800
        onTriggered: root.shown = false
    }
}
