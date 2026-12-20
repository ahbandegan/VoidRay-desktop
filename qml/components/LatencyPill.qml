import QtQuick
import VoidRay

Rectangle {
    id: root
    property bool hasLatency: false
    property int latencyMs: -9999
    property string latencyText: "-- ms"

    readonly property bool isGood: hasLatency && latencyMs >= 0 && latencyMs < 300
    readonly property bool isWarn: hasLatency && latencyMs >= 300 && latencyMs <= 700
    readonly property bool isBad: hasLatency && (latencyMs < 0 || latencyMs > 700)

    readonly property color bgColor: isGood ? StarRayTheme.successContainer
        : (isWarn ? StarRayTheme.warningContainer
        : (isBad ? StarRayTheme.errorContainer : StarRayTheme.surfaceContainerHigh))

    readonly property color fgColor: isGood ? StarRayTheme.textOnSuccessContainer
        : (isWarn ? StarRayTheme.warning
        : (isBad ? StarRayTheme.textOnErrorContainer : StarRayTheme.textOnSurfaceVariant))

    height: row.implicitHeight + 8
    width: row.implicitWidth + 16
    radius: height / 2
    color: bgColor

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 4

        MaterialIcon {
            anchors.verticalCenter: parent.verticalCenter
            name: "signal"
            iconSize: 14
            color: root.fgColor
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.latencyText
            font.family: StarRayTheme.fontMono
            font.pixelSize: 12
            font.weight: Font.Medium
            color: root.fgColor
        }
    }
}
