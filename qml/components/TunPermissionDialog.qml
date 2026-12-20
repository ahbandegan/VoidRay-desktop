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

    property bool passwordMode: false
    property bool autoConnectAfter: true
    property string reasonText: ""
    property bool busy: false

    function openPrompt(usePasswordMode, reason, autoConnect) {
        passwordMode = Boolean(usePasswordMode)
        reasonText = reason || ""
        autoConnectAfter = Boolean(autoConnect)
        busy = false
        passwordInput.text = ""
        open()
        if (passwordMode) {
            passwordInput.forceActiveFocus()
        }
    }

    onClosed: {
        passwordInput.text = ""
        busy = false
    }

    Connections {
        target: voidRay
        function onTunPermissionResult(ok, message) {
            if (!dialog.opened) return
            dialog.busy = false
            if (ok) {
                dialog.close()
            } else if (message && message.length > 0) {
                dialog.reasonText = message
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

        RowLayout {
            width: parent.width
            spacing: 12

            Rectangle {
                width: 40
                height: 40
                radius: StarRayTheme.radiusDefault
                color: StarRayTheme.primaryContainer

                MaterialIcon {
                    anchors.centerIn: parent
                    name: "verified_user"
                    iconSize: 22
                    color: StarRayTheme.primary
                }
            }

            Column {
                Layout.fillWidth: true
                spacing: 2

                Text {
                    width: parent.width
                    text: dialog.passwordMode
                        ? "Administrator Password"
                        : (voidRay.isWindows ? "Administrator Permission for TUN" : "Root Permission for TUN Mode")
                    font.family: StarRayTheme.fontDisplay
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                    color: StarRayTheme.textOnSurface
                    elide: Text.ElideRight
                }

                Text {
                    width: parent.width
                    text: voidRay.isWindows
                        ? "Windows requires Administrator rights to create a TUN adapter"
                        : (voidRay.selectedEngine === "sing-box"
                            ? "One-time CAP_NET_ADMIN grant for sing-box"
                            : "System routing privilege for Xray TUN")
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 12
                    color: StarRayTheme.textOnSurfaceVariant
                    elide: Text.ElideRight
                }
            }
        }

        Text {
            width: parent.width
            text: {
                if (voidRay.isWindows) {
                    return "TUN Mode routes all system applications through a virtual Wintun VPN interface. Restart VoidRay as Administrator to enable TUN Mode, or switch to Proxy Mode (no admin rights required)."
                }
                if (dialog.passwordMode) {
                    return "Enter your system administrator (sudo) password to authorize TUN Mode. Your password is sent directly to sudo and is never saved or logged."
                }
                if (voidRay.selectedEngine === "sing-box") {
                    return "TUN Mode routes all system applications through a virtual VPN interface (voidray0). Allow VoidRay to request administrator permission once so sing-box can manage system routes automatically."
                }
                return "TUN Mode routes all system applications through a virtual VPN interface (xray0). Allow VoidRay to request administrator permission to configure system routes and clean them up when you disconnect."
            }
            font.family: StarRayTheme.fontSans
            font.pixelSize: 13
            lineHeight: 1.35
            color: StarRayTheme.textOnSurfaceVariant
            wrapMode: Text.WordWrap
        }

        Rectangle {
            visible: dialog.reasonText.length > 0
            width: parent.width
            implicitHeight: reasonLbl.implicitHeight + 16
            radius: StarRayTheme.radiusSm
            color: StarRayTheme.warningContainer
            border.width: 1
            border.color: StarRayTheme.warning

            Text {
                id: reasonLbl
                anchors.fill: parent
                anchors.margins: 8
                text: dialog.reasonText
                font.family: StarRayTheme.fontSans
                font.pixelSize: 12
                color: StarRayTheme.textOnSurface
                wrapMode: Text.WordWrap
            }
        }

        // Password input (only shown if Polkit agent is unavailable on this desktop/WM)
        Column {
            visible: dialog.passwordMode
            width: parent.width
            spacing: 6

            Text {
                text: "Administrator Password"
                font.family: StarRayTheme.fontSans
                font.pixelSize: 12
                font.weight: Font.Medium
                color: StarRayTheme.textOnSurfaceVariant
            }

            Rectangle {
                width: parent.width
                height: 44
                radius: StarRayTheme.radiusDefault
                color: StarRayTheme.surfaceContainer
                border.width: 1
                border.color: passwordInput.activeFocus ? StarRayTheme.primary : StarRayTheme.outline

                TextInput {
                    id: passwordInput
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    verticalAlignment: TextInput.AlignVCenter
                    echoMode: TextInput.Password
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 14
                    color: StarRayTheme.textOnSurface
                    selectionColor: StarRayTheme.primaryContainer
                    clip: true

                    onAccepted: {
                        if (text.length > 0 && !dialog.busy) {
                            const pw = text
                            text = ""
                            dialog.busy = true
                            dialog.close()
                            voidRay.grantTunPermissionWithPassword(pw, dialog.autoConnectAfter)
                        }
                    }
                }
            }
        }

        // Action buttons
        Column {
            width: parent.width
            spacing: 8

            Rectangle {
                width: parent.width
                height: 44
                radius: StarRayTheme.radiusDefault
                color: (!dialog.busy && (!dialog.passwordMode || passwordInput.text.length > 0))
                    ? (allowMouse.containsMouse ? "#28E2FA" : StarRayTheme.primary)
                    : StarRayTheme.surfaceContainerHigh

                Text {
                    anchors.centerIn: parent
                    text: dialog.busy
                        ? "Authorizing..."
                        : (voidRay.isWindows
                            ? "Restart as Administrator"
                            : (dialog.passwordMode ? "Authorize & Enable TUN" : "Allow & Request Root Permission"))
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    color: (!dialog.busy && (!dialog.passwordMode || passwordInput.text.length > 0))
                        ? StarRayTheme.textOnPrimary
                        : StarRayTheme.textOnSurfaceVariant
                }

                MouseArea {
                    id: allowMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    enabled: !dialog.busy && (!dialog.passwordMode || passwordInput.text.length > 0)
                    onClicked: {
                        if (dialog.passwordMode) {
                            const pw = passwordInput.text
                            passwordInput.text = ""
                            dialog.busy = true
                            dialog.close()
                            voidRay.grantTunPermissionWithPassword(pw, dialog.autoConnectAfter)
                        } else {
                            dialog.close()
                            if (dialog.autoConnectAfter) {
                                voidRay.proceedConnectWithTun("")
                            } else {
                                voidRay.grantTunPermission()
                            }
                        }
                    }
                }
            }

            RowLayout {
                width: parent.width
                spacing: 8

                Rectangle {
                    Layout.fillWidth: true
                    height: 38
                    radius: StarRayTheme.radiusDefault
                    color: proxyFallbackMouse.containsMouse ? StarRayTheme.surfaceContainerHigh : StarRayTheme.surfaceContainer
                    border.width: 1
                    border.color: StarRayTheme.outline

                    Text {
                        anchors.centerIn: parent
                        text: "Use Proxy Mode"
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 13
                        font.weight: Font.Medium
                        color: StarRayTheme.textOnSurface
                    }

                    MouseArea {
                        id: proxyFallbackMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            dialog.close()
                            voidRay.selectProxyMode("SYSTEM_PROXY")
                            if (dialog.autoConnectAfter) {
                                voidRay.connectVpn()
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 38
                    radius: StarRayTheme.radiusDefault
                    color: cancelMouse.containsMouse ? StarRayTheme.surfaceContainerHigh : "transparent"
                    border.width: 1
                    border.color: StarRayTheme.outlineVariant

                    Text {
                        anchors.centerIn: parent
                        text: "Cancel"
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 13
                        font.weight: Font.Medium
                        color: StarRayTheme.textOnSurfaceVariant
                    }

                    MouseArea {
                        id: cancelMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: dialog.close()
                    }
                }
            }
        }
    }
}
