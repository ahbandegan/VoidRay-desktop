import QtQuick
import VoidRay

Item {
    id: root
    property string connectionState: "disconnected"
    signal clicked()

    readonly property bool isConnected: connectionState === "connected"
    readonly property bool isTransitioning: connectionState === "connecting"
        || connectionState === "preparing"
        || connectionState === "reconnecting"
        || connectionState === "disconnecting"

    readonly property string actionLabel: {
        if (connectionState === "connected") return "Disconnect"
        if (connectionState === "connecting" || connectionState === "preparing") return "Connecting"
        if (connectionState === "reconnecting") return "Reconnecting"
        if (connectionState === "disconnecting") return "Disconnecting"
        return "Connect"
    }

    width: 176
    height: 176
    scale: mouseArea.pressed ? 0.97 : 1.0
    Behavior on scale { NumberAnimation { duration: StarRayTheme.animDuration; easing.type: Easing.OutCubic } }

    // Outer cyan -> blue gradient ring (exact match to Android CentralPowerButton)
    Rectangle {
        anchors.fill: parent
        radius: width / 2
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: StarRayTheme.primary }
            GradientStop { position: 1.0; color: StarRayTheme.secondary }
        }
        rotation: 45
    }

    // Inner dark surface circle (4px inset)
    Rectangle {
        anchors.fill: parent
        anchors.margins: 4
        radius: width / 2
        color: mouseArea.pressed
            ? StarRayTheme.surfaceContainer
            : (mouseArea.containsMouse ? "#151F32" : StarRayTheme.surface)

        Behavior on color { ColorAnimation { duration: StarRayTheme.animDuration } }

        Column {
            anchors.centerIn: parent
            spacing: StarRayTheme.gutterSm

            // Power Icon (when idle/connected)
            MaterialIcon {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !root.isTransitioning
                name: "power"
                iconSize: 44
                color: (root.isConnected || root.isTransitioning)
                    ? StarRayTheme.primary
                    : StarRayTheme.textOnSurfaceVariant
            }

            // Smooth circular spinner (when connecting/disconnecting)
            Item {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: root.isTransitioning
                width: 40
                height: 40

                Canvas {
                    id: spinnerCanvas
                    anchors.fill: parent
                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.reset()
                        var cx = width / 2
                        var cy = height / 2
                        var r = width / 2 - 3
                        ctx.lineWidth = 3
                        ctx.strokeStyle = "#1E293B"
                        ctx.beginPath()
                        ctx.arc(cx, cy, r, 0, Math.PI * 2)
                        ctx.stroke()

                        ctx.strokeStyle = "#06D6F0"
                        ctx.lineCap = "round"
                        ctx.beginPath()
                        ctx.arc(cx, cy, r, -Math.PI / 2, Math.PI * 0.45)
                        ctx.stroke()
                    }
                    RotationAnimator on rotation {
                        from: 0
                        to: 360
                        duration: 900
                        loops: Animation.Infinite
                        running: root.isTransitioning
                    }
                }
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: root.actionLabel
                font.family: StarRayTheme.fontSans
                font.pixelSize: 14
                font.weight: Font.DemiBold
                color: StarRayTheme.textOnSurface
            }
        }
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
