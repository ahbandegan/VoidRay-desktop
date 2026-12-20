import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VoidRay

Popup {
    id: dialog
    modal: true
    focus: true
    anchors.centerIn: Overlay.overlay
    width: Math.min((parent ? parent.width : 460) - 32, 420)
    padding: 20
    closePolicy: voidRay.isInstallingCore
        ? Popup.NoAutoClose
        : (Popup.CloseOnEscape | Popup.CloseOnPressOutside)

    // targetMode: "" (auto/missing), "sing-box", "xray", or "all"
    property string targetMode: ""
    property string reason: "manual"
    property string localError: ""

    function openFor(target, openReason) {
        targetMode = target || ""
        reason = openReason || "manual"
        localError = ""
        voidRay.refreshCoreStatus()
        open()
    }

    readonly property bool bothMissing: !voidRay.singBoxInstalled && !voidRay.xrayInstalled
    readonly property string effectiveEngineLabel: {
        if (targetMode === "sing-box") return "sing-box"
        if (targetMode === "xray") return "Xray-core"
        if (targetMode === "all" || bothMissing) return "sing-box & Xray-core"
        return voidRay.selectedEngine === "xray" ? "Xray-core" : "sing-box"
    }

    readonly property string primaryActionLabel: {
        if (targetMode === "sing-box") {
            return voidRay.singBoxInstalled ? "Allow & Reinstall sing-box" : "Allow & Install sing-box"
        }
        if (targetMode === "xray") {
            return voidRay.xrayInstalled ? "Allow & Reinstall Xray-core" : "Allow & Install Xray-core"
        }
        if (targetMode === "all" || bothMissing) {
            return "Allow & Install Both Cores"
        }
        if (!voidRay.singBoxInstalled) return "Allow & Install sing-box"
        if (!voidRay.xrayInstalled) return "Allow & Install Xray-core"
        return "Allow & Reinstall " + effectiveEngineLabel
    }

    function runPrimaryInstall() {
        localError = ""
        if (targetMode === "sing-box") {
            voidRay.installCore("sing-box")
        } else if (targetMode === "xray") {
            voidRay.installCore("xray")
        } else if (targetMode === "all" || bothMissing) {
            voidRay.installAllCores()
        } else if (voidRay.anyCoreMissing) {
            voidRay.installMissingCores()
        } else {
            voidRay.installCore(voidRay.selectedEngine)
        }
    }

    Connections {
        target: voidRay
        function onCoreInstallFinished(success, message) {
            if (!dialog.opened) return
            if (success) {
                dialog.localError = ""
                dialog.close()
            } else {
                dialog.localError = message || "Core installation failed."
            }
        }
    }

    Overlay.modal: Rectangle {
        color: "#B3050810"
    }

    background: Rectangle {
        color: StarRayTheme.surface
        radius: StarRayTheme.radiusLg
        border.width: 1
        border.color: StarRayTheme.outline
    }

    Column {
        width: parent.width
        spacing: 14

        // Header
        RowLayout {
            width: parent.width
            spacing: 12

            Rectangle {
                width: 40
                height: 40
                radius: StarRayTheme.radiusDefault
                color: voidRay.isInstallingCore ? StarRayTheme.primaryContainer : StarRayTheme.warningContainer

                MaterialIcon {
                    anchors.centerIn: parent
                    name: voidRay.isInstallingCore ? "download" : "warning"
                    iconSize: 22
                    color: voidRay.isInstallingCore ? StarRayTheme.primary : StarRayTheme.warning
                }
            }

            Column {
                Layout.fillWidth: true
                spacing: 2

                Text {
                    width: parent.width
                    text: voidRay.isInstallingCore
                        ? "Installing VPN Core..."
                        : (dialog.reason === "connect"
                            ? "VPN Core Required"
                            : "Install VPN Core Binaries?")
                    font.family: StarRayTheme.fontDisplay
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                    color: StarRayTheme.textOnSurface
                    elide: Text.ElideRight
                }

                Text {
                    width: parent.width
                    text: voidRay.isInstallingCore
                        ? "Downloading official release from GitHub"
                        : "Permission required to download " + dialog.effectiveEngineLabel
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 12
                    color: StarRayTheme.textOnSurfaceVariant
                    elide: Text.ElideRight
                }
            }
        }

        // Explanation
        Text {
            visible: !voidRay.isInstallingCore
            width: parent.width
            text: "VoidRay Desktop runs official sing-box and Xray-core binaries locally instead of bundling large executables. Allow VoidRay to download and install the latest official release from GitHub into your local app folder (no admin rights needed)."
            font.family: StarRayTheme.fontSans
            font.pixelSize: 13
            lineHeight: 1.35
            color: StarRayTheme.textOnSurfaceVariant
            wrapMode: Text.WordWrap
        }

        // Core Status Card
        Rectangle {
            width: parent.width
            implicitHeight: statusCol.implicitHeight + 20
            radius: StarRayTheme.radiusDefault
            color: StarRayTheme.surfaceContainer
            border.width: 1
            border.color: StarRayTheme.outlineVariant

            Column {
                id: statusCol
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8

                // sing-box row
                RowLayout {
                    width: parent.width
                    spacing: 8

                    MaterialIcon {
                        name: voidRay.singBoxInstalled ? "check_circle" : "error_outline"
                        iconSize: 16
                        color: voidRay.singBoxInstalled ? StarRayTheme.success : StarRayTheme.warning
                    }
                    Text {
                        text: "sing-box"
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: StarRayTheme.textOnSurface
                    }
                    Text {
                        text: "SagerNet/sing-box"
                        font.family: StarRayTheme.fontMono
                        font.pixelSize: 11
                        color: StarRayTheme.textOnSurfaceVariant
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                    }
                    Rectangle {
                        height: 22
                        width: sbBadgeLbl.implicitWidth + 14
                        radius: height / 2
                        color: voidRay.singBoxInstalled ? StarRayTheme.successContainer : StarRayTheme.warningContainer
                        Text {
                            id: sbBadgeLbl
                            anchors.centerIn: parent
                            text: voidRay.singBoxInstalled ? "Installed" : "Missing"
                            font.family: StarRayTheme.fontSans
                            font.pixelSize: 11
                            font.weight: Font.Medium
                            color: voidRay.singBoxInstalled ? StarRayTheme.textOnSuccessContainer : StarRayTheme.warning
                        }
                    }
                }

                Rectangle { width: parent.width; height: 1; color: StarRayTheme.outlineVariant }

                // Xray row
                RowLayout {
                    width: parent.width
                    spacing: 8

                    MaterialIcon {
                        name: voidRay.xrayInstalled ? "check_circle" : "error_outline"
                        iconSize: 16
                        color: voidRay.xrayInstalled ? StarRayTheme.success : StarRayTheme.warning
                    }
                    Text {
                        text: "Xray-core"
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: StarRayTheme.textOnSurface
                    }
                    Text {
                        text: "XTLS/Xray-core"
                        font.family: StarRayTheme.fontMono
                        font.pixelSize: 11
                        color: StarRayTheme.textOnSurfaceVariant
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                    }
                    Rectangle {
                        height: 22
                        width: xrBadgeLbl.implicitWidth + 14
                        radius: height / 2
                        color: voidRay.xrayInstalled ? StarRayTheme.successContainer : StarRayTheme.warningContainer
                        Text {
                            id: xrBadgeLbl
                            anchors.centerIn: parent
                            text: voidRay.xrayInstalled ? "Installed" : "Missing"
                            font.family: StarRayTheme.fontSans
                            font.pixelSize: 11
                            font.weight: Font.Medium
                            color: voidRay.xrayInstalled ? StarRayTheme.textOnSuccessContainer : StarRayTheme.warning
                        }
                    }
                }

                Rectangle { width: parent.width; height: 1; color: StarRayTheme.outlineVariant }

                // Destination folder info
                Text {
                    width: parent.width
                    text: "Install folder: " + voidRay.coreInstallDir
                    font.family: StarRayTheme.fontMono
                    font.pixelSize: 10
                    color: StarRayTheme.textOnSurfaceVariant
                    elide: Text.ElideMiddle
                }
            }
        }

        // Progress Section (while installing)
        Column {
            visible: voidRay.isInstallingCore
            width: parent.width
            spacing: 8

            Text {
                width: parent.width
                text: voidRay.coreInstallStatus.length > 0 ? voidRay.coreInstallStatus : "Preparing download..."
                font.family: StarRayTheme.fontSans
                font.pixelSize: 12
                font.weight: Font.Medium
                color: StarRayTheme.textOnSurface
                elide: Text.ElideRight
            }

            Rectangle {
                id: progressTrack
                width: parent.width
                height: 8
                radius: 4
                color: StarRayTheme.surfaceContainerHigh
                clip: true

                Rectangle {
                    visible: voidRay.coreInstallProgress >= 0
                    height: parent.height
                    width: Math.max(8, parent.width * Math.min(1.0, Math.max(0.0, voidRay.coreInstallProgress)))
                    radius: 4
                    color: StarRayTheme.primary

                    Behavior on width { NumberAnimation { duration: 140 } }
                }

                Rectangle {
                    id: indeterminateBar
                    visible: voidRay.coreInstallProgress < 0
                    width: parent.width * 0.35
                    height: parent.height
                    radius: 4
                    color: StarRayTheme.primary

                    SequentialAnimation on x {
                        running: indeterminateBar.visible && dialog.opened
                        loops: Animation.Infinite
                        NumberAnimation { from: -indeterminateBar.width; to: progressTrack.width; duration: 1100; easing.type: Easing.InOutQuad }
                    }
                }
            }
        }

        // Error callout (if download/extract failed)
        Rectangle {
            visible: !voidRay.isInstallingCore && dialog.localError.length > 0
            width: parent.width
            implicitHeight: errTxt.implicitHeight + 16
            radius: StarRayTheme.radiusSm
            color: StarRayTheme.errorContainer
            border.width: 1
            border.color: StarRayTheme.error

            Text {
                id: errTxt
                anchors.fill: parent
                anchors.margins: 8
                text: dialog.localError
                font.family: StarRayTheme.fontSans
                font.pixelSize: 12
                color: StarRayTheme.textOnErrorContainer
                wrapMode: Text.WordWrap
            }
        }

        // Buttons when NOT installing
        Column {
            visible: !voidRay.isInstallingCore
            width: parent.width
            spacing: 8

            // Primary Install Button
            Rectangle {
                width: parent.width
                height: 44
                radius: StarRayTheme.radiusDefault
                color: primaryBtnMouse.containsMouse ? "#28E2FA" : StarRayTheme.primary

                Row {
                    anchors.centerIn: parent
                    spacing: 8

                    MaterialIcon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: "download"
                        iconSize: 18
                        color: StarRayTheme.textOnPrimary
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: dialog.localError.length > 0 ? "Retry Installation" : dialog.primaryActionLabel
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        color: StarRayTheme.textOnPrimary
                    }
                }

                MouseArea {
                    id: primaryBtnMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: dialog.runPrimaryInstall()
                }
            }

            // Secondary row: "Install Active Only" (when both missing) + "Not Now"
            RowLayout {
                width: parent.width
                spacing: 8

                Rectangle {
                    visible: dialog.bothMissing && dialog.targetMode !== "sing-box" && dialog.targetMode !== "xray"
                    Layout.fillWidth: true
                    height: 38
                    radius: StarRayTheme.radiusDefault
                    color: activeOnlyMouse.containsMouse ? StarRayTheme.surfaceContainerHigh : StarRayTheme.surfaceContainer
                    border.width: 1
                    border.color: StarRayTheme.outline

                    Text {
                        anchors.centerIn: parent
                        text: "Install " + (voidRay.selectedEngine === "xray" ? "Xray" : "sing-box") + " Only"
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 13
                        font.weight: Font.Medium
                        color: StarRayTheme.textOnSurface
                    }

                    MouseArea {
                        id: activeOnlyMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            dialog.localError = ""
                            voidRay.installCore(voidRay.selectedEngine)
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 38
                    radius: StarRayTheme.radiusDefault
                    color: cancelBtnMouse.containsMouse ? StarRayTheme.surfaceContainerHigh : "transparent"
                    border.width: 1
                    border.color: StarRayTheme.outlineVariant

                    Text {
                        anchors.centerIn: parent
                        text: "Not Now"
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 13
                        font.weight: Font.Medium
                        color: StarRayTheme.textOnSurfaceVariant
                    }

                    MouseArea {
                        id: cancelBtnMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: dialog.close()
                    }
                }
            }
        }

        // Cancel button while installing
        Rectangle {
            visible: voidRay.isInstallingCore
            width: parent.width
            height: 40
            radius: StarRayTheme.radiusDefault
            color: stopBtnMouse.containsMouse ? StarRayTheme.errorContainer : StarRayTheme.surfaceContainer
            border.width: 1
            border.color: StarRayTheme.outline

            Text {
                anchors.centerIn: parent
                text: "Cancel Download"
                font.family: StarRayTheme.fontSans
                font.pixelSize: 13
                font.weight: Font.Medium
                color: StarRayTheme.textOnSurface
            }

            MouseArea {
                id: stopBtnMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: voidRay.cancelCoreInstall()
            }
        }
    }
}
