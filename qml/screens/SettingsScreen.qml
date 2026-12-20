import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VoidRay

Item {
    id: root

    signal requestCoreInstall(string target)

    property string infoDialogTitle: ""
    property string infoDialogBody: ""

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: mainColumn.implicitHeight + 32
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

        Column {
            id: mainColumn
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(parent.width - StarRayTheme.pageMargin * 2, 600)
            spacing: StarRayTheme.gutterLg

            // Header (matches Android SettingsScreen)
            Column {
                width: parent.width
                topPadding: 16
                spacing: 2

                Text {
                    text: "Settings"
                    font.family: StarRayTheme.fontDisplay
                    font.pixelSize: 28
                    font.weight: Font.DemiBold
                    color: StarRayTheme.textOnBackground
                }
                Text {
                    text: "Connection engine and app preferences"
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 12
                    color: StarRayTheme.textOnSurfaceVariant
                }
            }

            // Connection Settings Group
            Column {
                width: parent.width
                spacing: StarRayTheme.gutterSm

                Text {
                    text: "Connection"
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: StarRayTheme.textOnSurfaceVariant
                    leftPadding: 4
                }

                StarRayCard {
                    width: parent.width
                    implicitHeight: connCol.implicitHeight

                    Column {
                        id: connCol
                        width: parent.width

                        // VPN Engine Row (sing-box / Xray segmented pill)
                        RowLayout {
                            width: parent.width - 32
                            anchors.horizontalCenter: parent.horizontalCenter
                            height: 68
                            spacing: StarRayTheme.gutterMd

                            MaterialIcon { name: "memory"; iconSize: 20; color: StarRayTheme.primary }

                            Column {
                                Layout.fillWidth: true
                                Text { text: "VPN Engine"; font.family: StarRayTheme.fontSans; font.pixelSize: 16; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                                Text { text: "Core routing backend"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                            }

                            // Segmented Control
                            Rectangle {
                                height: 36
                                width: segRow.implicitWidth + 8
                                radius: height / 2
                                color: StarRayTheme.surfaceContainer
                                border.width: 1
                                border.color: StarRayTheme.outlineVariant

                                Row {
                                    id: segRow
                                    anchors.centerIn: parent
                                    spacing: 2

                                    Repeater {
                                        model: [
                                            { key: "sing-box", label: "sing-box" },
                                            { key: "xray", label: "Xray" }
                                        ]

                                        Rectangle {
                                            readonly property bool sel: voidRay.selectedEngine === modelData.key
                                            height: 28
                                            width: segLbl.implicitWidth + 24
                                            radius: height / 2
                                            color: sel ? StarRayTheme.primary : "transparent"

                                            Behavior on color { ColorAnimation { duration: StarRayTheme.animDuration } }

                                            Text {
                                                id: segLbl
                                                anchors.centerIn: parent
                                                text: modelData.label
                                                font.family: StarRayTheme.fontSans
                                                font.pixelSize: 12
                                                font.weight: Font.Medium
                                                color: parent.sel ? StarRayTheme.textOnPrimary : StarRayTheme.textOnSurfaceVariant
                                            }

                                            MouseArea {
                                                anchors.fill: parent
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: voidRay.selectEngine(modelData.key)
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        Rectangle { width: parent.width; height: 1; color: StarRayTheme.outlineVariant }

                        // Connection Mode Row (Proxy Mode / TUN Mode)
                        RowLayout {
                            width: parent.width - 32
                            anchors.horizontalCenter: parent.horizontalCenter
                            height: 68
                            spacing: StarRayTheme.gutterMd

                            MaterialIcon { name: voidRay.isTunMode ? "verified_user" : "public"; iconSize: 20; color: StarRayTheme.primary }

                            Column {
                                Layout.fillWidth: true
                                Text { text: "Connection Mode"; font.family: StarRayTheme.fontSans; font.pixelSize: 16; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                                Text {
                                    text: voidRay.isTunMode ? "TUN Mode (all system traffic)" : "Proxy Mode (HTTP/SOCKS5)"
                                    font.family: StarRayTheme.fontSans
                                    font.pixelSize: 12
                                    color: StarRayTheme.textOnSurfaceVariant
                                }
                            }

                            Rectangle {
                                height: 36
                                width: modeSegSettingsRow.implicitWidth + 8
                                radius: height / 2
                                color: StarRayTheme.surfaceContainer
                                border.width: 1
                                border.color: StarRayTheme.outlineVariant

                                Row {
                                    id: modeSegSettingsRow
                                    anchors.centerIn: parent
                                    spacing: 2

                                    Repeater {
                                        model: [
                                            { key: "SYSTEM_PROXY", label: "Proxy" },
                                            { key: "TUN", label: "TUN" }
                                        ]

                                        Rectangle {
                                            readonly property bool sel: (modelData.key === "TUN") ? voidRay.isTunMode : !voidRay.isTunMode
                                            height: 28
                                            width: msLbl.implicitWidth + 24
                                            radius: height / 2
                                            color: sel ? StarRayTheme.primary : "transparent"

                                            Behavior on color { ColorAnimation { duration: StarRayTheme.animDuration } }

                                            Text {
                                                id: msLbl
                                                anchors.centerIn: parent
                                                text: modelData.label
                                                font.family: StarRayTheme.fontSans
                                                font.pixelSize: 12
                                                font.weight: Font.Medium
                                                color: parent.sel ? StarRayTheme.textOnPrimary : StarRayTheme.textOnSurfaceVariant
                                            }

                                            MouseArea {
                                                anchors.fill: parent
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: voidRay.selectProxyMode(modelData.key)
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        Rectangle { width: parent.width; height: 1; color: StarRayTheme.outlineVariant }

                        // Auto Connect
                        Item {
                            width: parent.width
                            height: 68
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 16
                                anchors.rightMargin: 16
                                spacing: StarRayTheme.gutterMd

                                MaterialIcon { name: "bolt"; iconSize: 20; color: StarRayTheme.primary }
                                Column {
                                    Layout.fillWidth: true
                                    Text { text: "Auto Connect"; font.family: StarRayTheme.fontSans; font.pixelSize: 16; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                                    Text { text: "Connect automatically on app launch"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                                }
                                StarRaySwitch {
                                    checked: voidRay.autoConnectOnLaunch
                                    onToggled: function(v) { voidRay.setAutoConnectOnLaunch(v) }
                                }
                            }
                        }

                        Rectangle { width: parent.width; height: 1; color: StarRayTheme.outlineVariant }

                        // Automatic Reconnection
                        Item {
                            width: parent.width
                            height: 68
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 16
                                anchors.rightMargin: 16
                                spacing: StarRayTheme.gutterMd

                                MaterialIcon { name: "autorenew"; iconSize: 20; color: StarRayTheme.primary }
                                Column {
                                    Layout.fillWidth: true
                                    Text { text: "Automatic Reconnection"; font.family: StarRayTheme.fontSans; font.pixelSize: 16; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                                    Text { text: "Reconnect if your network drops"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                                }
                                StarRaySwitch {
                                    checked: voidRay.reconnectOnNetworkChange
                                    onToggled: function(v) { voidRay.setReconnectOnNetworkChange(v) }
                                }
                            }
                        }

                        Rectangle { width: parent.width; height: 1; color: StarRayTheme.outlineVariant }

                        // Close to System Tray (Desktop convenience)
                        Item {
                            width: parent.width
                            height: 68
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 16
                                anchors.rightMargin: 16
                                spacing: StarRayTheme.gutterMd

                                MaterialIcon { name: "desktop"; iconSize: 20; color: StarRayTheme.primary }
                                Column {
                                    Layout.fillWidth: true
                                    Text { text: "Minimize to System Tray"; font.family: StarRayTheme.fontSans; font.pixelSize: 16; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                                    Text { text: "Keep VPN running when closing window"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                                }
                                StarRaySwitch {
                                    checked: voidRay.closeToTray
                                    onToggled: function(v) { voidRay.setCloseToTray(v) }
                                }
                            }
                        }
                    }
                }
            }

            // Network Settings Group
            Column {
                width: parent.width
                spacing: StarRayTheme.gutterSm

                Text {
                    text: "Network"
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: StarRayTheme.textOnSurfaceVariant
                    leftPadding: 4
                }

                StarRayCard {
                    width: parent.width
                    implicitHeight: netCol.implicitHeight

                    Column {
                        id: netCol
                        width: parent.width

                        // Proxy Mode & Core Binaries (Desktop equivalent of Split Tunneling slot)
                        Rectangle {
                            width: parent.width
                            height: 68
                            color: proxyRowMouse.containsMouse ? StarRayTheme.surfaceContainer : "transparent"

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 16
                                anchors.rightMargin: 16
                                spacing: StarRayTheme.gutterMd

                                MaterialIcon { name: "call_split"; iconSize: 20; color: StarRayTheme.primary }
                                Column {
                                    Layout.fillWidth: true
                                    Text { text: "Proxy Mode & Cores"; font.family: StarRayTheme.fontSans; font.pixelSize: 16; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                                    Text {
                                        text: !voidRay.activeCoreInstalled
                                            ? "Core missing • Click to install " + (voidRay.selectedEngine === "xray" ? "Xray" : "sing-box")
                                            : ("SOCKS5 :" + voidRay.localSocksPort + " • HTTP :" + voidRay.localHttpPort)
                                        font.family: StarRayTheme.fontSans
                                        font.pixelSize: 12
                                        color: !voidRay.activeCoreInstalled ? StarRayTheme.warning : StarRayTheme.textOnSurfaceVariant
                                    }
                                }
                                Rectangle {
                                    visible: !voidRay.activeCoreInstalled
                                    height: 22
                                    width: missingPillLbl.implicitWidth + 14
                                    radius: height / 2
                                    color: StarRayTheme.warningContainer
                                    Text {
                                        id: missingPillLbl
                                        anchors.centerIn: parent
                                        text: "Install"
                                        font.family: StarRayTheme.fontSans
                                        font.pixelSize: 11
                                        font.weight: Font.DemiBold
                                        color: StarRayTheme.warning
                                    }
                                }
                                Text { visible: voidRay.activeCoreInstalled; text: voidRay.proxyModeLabel; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                                MaterialIcon { name: "chevron_right"; iconSize: 20; color: StarRayTheme.textOnSurfaceVariant }
                            }

                            MouseArea {
                                id: proxyRowMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: proxySheet.open()
                            }
                        }

                        Rectangle { width: parent.width; height: 1; color: StarRayTheme.outlineVariant }

                        // DNS & Routing
                        Rectangle {
                            width: parent.width
                            height: 68
                            color: dnsRowMouse.containsMouse ? StarRayTheme.surfaceContainer : "transparent"

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 16
                                anchors.rightMargin: 16
                                spacing: StarRayTheme.gutterMd

                                MaterialIcon { name: "dns"; iconSize: 20; color: StarRayTheme.primary }
                                Column {
                                    Layout.fillWidth: true
                                    Text { text: "DNS & Routing"; font.family: StarRayTheme.fontSans; font.pixelSize: 16; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                                    Text { text: voidRay.dnsSubtitle; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                                }
                                MaterialIcon { name: "chevron_right"; iconSize: 20; color: StarRayTheme.textOnSurfaceVariant }
                            }

                            MouseArea {
                                id: dnsRowMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: dnsSheet.open()
                            }
                        }
                    }
                }
            }

            // Application Settings Group
            Column {
                width: parent.width
                spacing: StarRayTheme.gutterSm

                Text {
                    text: "Application"
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: StarRayTheme.textOnSurfaceVariant
                    leftPadding: 4
                }

                StarRayCard {
                    width: parent.width
                    implicitHeight: appCol.implicitHeight

                    Column {
                        id: appCol
                        width: parent.width

                        // Language
                        Rectangle {
                            width: parent.width
                            height: 68
                            color: langMouse.containsMouse ? StarRayTheme.surfaceContainer : "transparent"
                            RowLayout {
                                anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 16; spacing: StarRayTheme.gutterMd
                                MaterialIcon { name: "language"; iconSize: 20; color: StarRayTheme.primary }
                                Column {
                                    Layout.fillWidth: true
                                    Text { text: "Language"; font.family: StarRayTheme.fontSans; font.pixelSize: 16; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                                    Text { text: "English"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                                }
                                MaterialIcon { name: "chevron_right"; iconSize: 20; color: StarRayTheme.textOnSurfaceVariant }
                            }
                            MouseArea {
                                id: langMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.infoDialogTitle = "Language"
                                    root.infoDialogBody = "VoidRay currently uses English for clear, consistent technical labels across all engines."
                                    infoDialog.open()
                                }
                            }
                        }

                        Rectangle { width: parent.width; height: 1; color: StarRayTheme.outlineVariant }

                        // Theme
                        Rectangle {
                            width: parent.width
                            height: 68
                            color: themeMouse.containsMouse ? StarRayTheme.surfaceContainer : "transparent"
                            RowLayout {
                                anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 16; spacing: StarRayTheme.gutterMd
                                MaterialIcon { name: "dark_mode"; iconSize: 20; color: StarRayTheme.primary }
                                Column {
                                    Layout.fillWidth: true
                                    Text { text: "Theme"; font.family: StarRayTheme.fontSans; font.pixelSize: 16; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                                    Text { text: "Dark"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                                }
                                MaterialIcon { name: "chevron_right"; iconSize: 20; color: StarRayTheme.textOnSurfaceVariant }
                            }
                            MouseArea {
                                id: themeMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.infoDialogTitle = "StarRay Dark System"
                                    root.infoDialogBody = "VoidRay uses the obsidian dark palette (#090D16) designed for low-glare readability and high contrast."
                                    infoDialog.open()
                                }
                            }
                        }

                        Rectangle { width: parent.width; height: 1; color: StarRayTheme.outlineVariant }

                        // Connection Logs
                        Rectangle {
                            width: parent.width
                            height: 68
                            color: logsMouse.containsMouse ? StarRayTheme.surfaceContainer : "transparent"
                            RowLayout {
                                anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 16; spacing: StarRayTheme.gutterMd
                                MaterialIcon { name: "terminal"; iconSize: 20; color: StarRayTheme.primary }
                                Column {
                                    Layout.fillWidth: true
                                    Text { text: "Connection Logs"; font.family: StarRayTheme.fontSans; font.pixelSize: 16; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                                    Text { text: voidRay.logCount + " sanitized entries • Level: " + voidRay.logLevel; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                                }
                                MaterialIcon { name: "chevron_right"; iconSize: 20; color: StarRayTheme.textOnSurfaceVariant }
                            }
                            MouseArea {
                                id: logsMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                onClicked: logsSheet.open()
                            }
                        }

                        Rectangle { width: parent.width; height: 1; color: StarRayTheme.outlineVariant }

                        // About VoidRay
                        Rectangle {
                            width: parent.width
                            height: 68
                            color: aboutMouse.containsMouse ? StarRayTheme.surfaceContainer : "transparent"
                            RowLayout {
                                anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 16; spacing: StarRayTheme.gutterMd

                                Rectangle {
                                    width: 24; height: 24; radius: StarRayTheme.radiusSm; clip: true; color: StarRayTheme.primaryContainer
                                    Image { anchors.fill: parent; source: "qrc:/voidray/icons/voidray.png"; fillMode: Image.PreserveAspectCrop; smooth: true }
                                }
                                Column {
                                    Layout.fillWidth: true
                                    Text { text: "About VoidRay"; font.family: StarRayTheme.fontSans; font.pixelSize: 16; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                                    Text { text: "Version " + voidRay.appVersionText; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                                }
                                MaterialIcon { name: "chevron_right"; iconSize: 20; color: StarRayTheme.textOnSurfaceVariant }
                            }
                            MouseArea {
                                id: aboutMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                onClicked: aboutDialog.open()
                            }
                        }
                    }
                }
            }
        }
    }

    // =========================================================================
    // Modal Sheets & Dialogs
    // =========================================================================

    // Proxy Mode & Core Binaries Popup
    Popup {
        id: proxySheet
        modal: true
        anchors.centerIn: parent
        width: Math.min(root.width - 32, 430)
        padding: 20
        property string modeSel: voidRay.proxyMode
        background: Rectangle { color: StarRayTheme.surface; radius: StarRayTheme.radiusLg; border.width: 1; border.color: StarRayTheme.outline }
        onOpened: {
            modeSel = voidRay.proxyMode
            socksPortField.text = String(voidRay.localSocksPort)
            httpPortField.text = String(voidRay.localHttpPort)
            sbPathField.text = voidRay.singBoxBinaryPath
            xrayPathField.text = voidRay.xrayBinaryPath
        }

        Column {
            width: parent.width
            spacing: 12

            Text { text: "Proxy Mode & Cores"; font.family: StarRayTheme.fontSans; font.pixelSize: 18; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }

            Row {
                spacing: 8
                Repeater {
                    model: [
                        { key: "SYSTEM_PROXY", label: "Proxy Mode" },
                        { key: "TUN", label: "TUN Mode" },
                        { key: "LOCAL_ONLY", label: "Local Only" }
                    ]
                    Rectangle {
                        readonly property bool sel: proxySheet.modeSel === modelData.key
                        height: 30; width: mLbl.implicitWidth + 24; radius: height / 2
                        color: sel ? StarRayTheme.primaryContainer : StarRayTheme.surfaceContainer
                        border.width: 1; border.color: sel ? StarRayTheme.primary : StarRayTheme.outlineVariant
                        Text { id: mLbl; anchors.centerIn: parent; text: modelData.label; font.family: StarRayTheme.fontSans; font.pixelSize: 12; font.weight: Font.Medium; color: parent.sel ? StarRayTheme.textOnPrimaryContainer : StarRayTheme.textOnSurfaceVariant }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: proxySheet.modeSel = modelData.key }
                    }
                }
            }

            RowLayout {
                width: parent.width
                spacing: 8
                StarRayTextField { id: socksPortField; Layout.fillWidth: true; label: "SOCKS5 / Mixed Port" }
                StarRayTextField { id: httpPortField; Layout.fillWidth: true; label: "HTTP Port (Xray)" }
            }

            StarRayTextField { id: sbPathField; width: parent.width; label: "Custom sing-box Path (Optional)"; placeholderText: "Auto-detected from PATH or cores/" }
            StarRayTextField { id: xrayPathField; width: parent.width; label: "Custom xray Path (Optional)"; placeholderText: "Auto-detected from PATH or cores/" }

            // TUN Mode Permission Row (Linux CAP_NET_ADMIN one-time setup for sing-box)
            Rectangle {
                visible: voidRay.singBoxInstalled
                width: parent.width
                implicitHeight: tunPermRow.implicitHeight + 16
                radius: StarRayTheme.radiusDefault
                color: StarRayTheme.surfaceContainer
                border.width: 1
                border.color: voidRay.tunCapabilityGranted ? StarRayTheme.success : StarRayTheme.outlineVariant

                RowLayout {
                    id: tunPermRow
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 8

                    MaterialIcon {
                        name: voidRay.tunCapabilityGranted ? "check_circle" : "verified_user"
                        iconSize: 16
                        color: voidRay.tunCapabilityGranted ? StarRayTheme.success : StarRayTheme.primary
                    }
                    Column {
                        Layout.fillWidth: true
                        spacing: 1
                        Text {
                            text: "TUN System Permission"
                            font.family: StarRayTheme.fontSans
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                            color: StarRayTheme.textOnSurface
                        }
                        Text {
                            width: parent.width
                            text: voidRay.tunCapabilityGranted
                                ? "Granted (no password needed to toggle TUN)"
                                : "Grant once so sing-box can route all system traffic"
                            font.family: StarRayTheme.fontSans
                            font.pixelSize: 10
                            color: StarRayTheme.textOnSurfaceVariant
                            elide: Text.ElideRight
                        }
                    }
                    Rectangle {
                        visible: !voidRay.tunCapabilityGranted
                        height: 28
                        width: grantTunLbl.implicitWidth + 20
                        radius: height / 2
                        color: StarRayTheme.primary
                        Text {
                            id: grantTunLbl
                            anchors.centerIn: parent
                            text: "Grant"
                            font.family: StarRayTheme.fontSans
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            color: StarRayTheme.textOnPrimary
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: voidRay.grantTunPermission()
                        }
                    }
                }
            }

            // Managed Core Binaries Installer Section
            Rectangle {
                width: parent.width
                implicitHeight: coreMgrCol.implicitHeight + 16
                radius: StarRayTheme.radiusDefault
                color: StarRayTheme.surfaceContainer
                border.width: 1
                border.color: StarRayTheme.outlineVariant

                Column {
                    id: coreMgrCol
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 8

                    Text {
                        text: "VPN Core Binaries"
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        color: StarRayTheme.textOnSurfaceVariant
                    }

                    // sing-box install row
                    RowLayout {
                        width: parent.width
                        spacing: 8

                        MaterialIcon {
                            name: voidRay.singBoxInstalled ? "check_circle" : "error_outline"
                            iconSize: 16
                            color: voidRay.singBoxInstalled ? StarRayTheme.success : StarRayTheme.warning
                        }
                        Column {
                            Layout.fillWidth: true
                            spacing: 1
                            Text { text: "sing-box"; font.family: StarRayTheme.fontSans; font.pixelSize: 13; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                            Text {
                                width: parent.width
                                text: voidRay.singBoxInstalled ? voidRay.singBoxVersionText : "Not installed"
                                font.family: StarRayTheme.fontMono
                                font.pixelSize: 10
                                color: StarRayTheme.textOnSurfaceVariant
                                elide: Text.ElideRight
                            }
                        }
                        Rectangle {
                            height: 28
                            width: sbInstLbl.implicitWidth + 20
                            radius: height / 2
                            color: voidRay.singBoxInstalled ? StarRayTheme.surfaceContainerHigh : StarRayTheme.primary
                            border.width: voidRay.singBoxInstalled ? 1 : 0
                            border.color: StarRayTheme.outline
                            Text {
                                id: sbInstLbl
                                anchors.centerIn: parent
                                text: voidRay.singBoxInstalled ? "Update" : "Install"
                                font.family: StarRayTheme.fontSans
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                color: voidRay.singBoxInstalled ? StarRayTheme.textOnSurface : StarRayTheme.textOnPrimary
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    proxySheet.close()
                                    root.requestCoreInstall("sing-box")
                                }
                            }
                        }
                    }

                    Rectangle { width: parent.width; height: 1; color: StarRayTheme.outlineVariant }

                    // xray install row
                    RowLayout {
                        width: parent.width
                        spacing: 8

                        MaterialIcon {
                            name: voidRay.xrayInstalled ? "check_circle" : "error_outline"
                            iconSize: 16
                            color: voidRay.xrayInstalled ? StarRayTheme.success : StarRayTheme.warning
                        }
                        Column {
                            Layout.fillWidth: true
                            spacing: 1
                            Text { text: "Xray-core"; font.family: StarRayTheme.fontSans; font.pixelSize: 13; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                            Text {
                                width: parent.width
                                text: voidRay.xrayInstalled ? voidRay.xrayVersionText : "Not installed"
                                font.family: StarRayTheme.fontMono
                                font.pixelSize: 10
                                color: StarRayTheme.textOnSurfaceVariant
                                elide: Text.ElideRight
                            }
                        }
                        Rectangle {
                            height: 28
                            width: xrInstLbl.implicitWidth + 20
                            radius: height / 2
                            color: voidRay.xrayInstalled ? StarRayTheme.surfaceContainerHigh : StarRayTheme.primary
                            border.width: voidRay.xrayInstalled ? 1 : 0
                            border.color: StarRayTheme.outline
                            Text {
                                id: xrInstLbl
                                anchors.centerIn: parent
                                text: voidRay.xrayInstalled ? "Update" : "Install"
                                font.family: StarRayTheme.fontSans
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                color: voidRay.xrayInstalled ? StarRayTheme.textOnSurface : StarRayTheme.textOnPrimary
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    proxySheet.close()
                                    root.requestCoreInstall("xray")
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                width: parent.width; height: 44; radius: StarRayTheme.radiusDefault; color: StarRayTheme.primary
                Text { anchors.centerIn: parent; text: "Save Settings"; font.family: StarRayTheme.fontSans; font.pixelSize: 14; font.weight: Font.DemiBold; color: StarRayTheme.textOnPrimary }
                MouseArea {
                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        voidRay.updateProxySettings(
                            proxySheet.modeSel,
                            parseInt(socksPortField.text) || 2080,
                            parseInt(httpPortField.text) || 2081,
                            sbPathField.text,
                            xrayPathField.text)
                        proxySheet.close()
                    }
                }
            }
        }
    }

    // DNS & Routing Popup (exact match to Android DnsAndRoutingSheetContent)
    Popup {
        id: dnsSheet
        modal: true
        anchors.centerIn: parent
        width: Math.min(root.width - 32, 440)
        padding: 20
        property string routingSel: voidRay.routingMode
        property bool ipv6Sel: voidRay.ipv6Enabled
        property bool sniffSel: voidRay.enableSniffing
        property bool fakeDnsSel: voidRay.enableFakeDns
        background: Rectangle { color: StarRayTheme.surface; radius: StarRayTheme.radiusLg; border.width: 1; border.color: StarRayTheme.outline }
        onOpened: {
            dnsPrimaryField.text = voidRay.dnsPrimary
            dnsSecondaryField.text = voidRay.dnsSecondary
            mtuField.text = String(voidRay.mtu)
            routingSel = voidRay.routingMode
            ipv6Sel = voidRay.ipv6Enabled
            sniffSel = voidRay.enableSniffing
            fakeDnsSel = voidRay.enableFakeDns
        }

        Column {
            width: parent.width
            spacing: 12

            Text { text: "DNS & Routing"; font.family: StarRayTheme.fontSans; font.pixelSize: 18; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }

            // DNS Presets
            Row {
                spacing: 6
                Repeater {
                    model: [
                        { label: "Cloudflare", p: "1.1.1.1", s: "1.0.0.1" },
                        { label: "Google", p: "8.8.8.8", s: "8.8.4.4" },
                        { label: "Quad9", p: "9.9.9.9", s: "149.112.112.112" },
                        { label: "AdGuard", p: "94.140.14.14", s: "94.140.15.15" }
                    ]
                    Rectangle {
                        readonly property bool sel: dnsPrimaryField.text === modelData.p
                        height: 28; width: pLbl.implicitWidth + 20; radius: height / 2
                        color: sel ? StarRayTheme.primaryContainer : StarRayTheme.surfaceContainer
                        border.width: 1; border.color: sel ? StarRayTheme.primary : StarRayTheme.outlineVariant
                        Text { id: pLbl; anchors.centerIn: parent; text: modelData.label; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: parent.sel ? StarRayTheme.textOnPrimaryContainer : StarRayTheme.textOnSurfaceVariant }
                        MouseArea {
                            anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                            onClicked: { dnsPrimaryField.text = modelData.p; dnsSecondaryField.text = modelData.s }
                        }
                    }
                }
            }

            RowLayout {
                width: parent.width; spacing: 8
                StarRayTextField { id: dnsPrimaryField; Layout.fillWidth: true; label: "Primary DNS" }
                StarRayTextField { id: dnsSecondaryField; Layout.fillWidth: true; label: "Secondary DNS" }
            }

            Text { text: "Routing Mode"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; font.weight: Font.Medium; color: StarRayTheme.textOnSurfaceVariant }

            Row {
                spacing: 6
                Repeater {
                    model: [
                        { key: "BYPASS_LAN", label: "Bypass LAN" },
                        { key: "GLOBAL", label: "Global" },
                        { key: "BYPASS_LAN_AND_LOCAL_DOMAINS", label: "Bypass LAN & Local" }
                    ]
                    Rectangle {
                        readonly property bool sel: dnsSheet.routingSel === modelData.key
                        height: 28; width: rLbl.implicitWidth + 20; radius: height / 2
                        color: sel ? StarRayTheme.primaryContainer : StarRayTheme.surfaceContainer
                        border.width: 1; border.color: sel ? StarRayTheme.primary : StarRayTheme.outlineVariant
                        Text { id: rLbl; anchors.centerIn: parent; text: modelData.label; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: parent.sel ? StarRayTheme.textOnPrimaryContainer : StarRayTheme.textOnSurfaceVariant }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: dnsSheet.routingSel = modelData.key }
                    }
                }
            }

            StarRayTextField { id: mtuField; width: parent.width; label: "TUN MTU (1280–9000)" }

            RowLayout {
                width: parent.width
                Column {
                    Layout.fillWidth: true
                    Text { text: "IPv6 Routing"; font.family: StarRayTheme.fontSans; font.pixelSize: 14; font.weight: Font.Medium; color: StarRayTheme.textOnSurface }
                    Text { text: "Enable IPv6 addresses inside the tunnel"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                }
                StarRaySwitch { checked: dnsSheet.ipv6Sel; onToggled: function(v) { dnsSheet.ipv6Sel = v } }
            }
            RowLayout {
                width: parent.width
                Column {
                    Layout.fillWidth: true
                    Text { text: "Traffic Sniffing"; font.family: StarRayTheme.fontSans; font.pixelSize: 14; font.weight: Font.Medium; color: StarRayTheme.textOnSurface }
                    Text { text: "Detect destination domains for accurate routing"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                }
                StarRaySwitch { checked: dnsSheet.sniffSel; onToggled: function(v) { dnsSheet.sniffSel = v } }
            }
            RowLayout {
                width: parent.width
                Column {
                    Layout.fillWidth: true
                    Text { text: "FakeDNS"; font.family: StarRayTheme.fontSans; font.pixelSize: 14; font.weight: Font.Medium; color: StarRayTheme.textOnSurface }
                    Text { text: "Reduce DNS round-trips for proxied domains"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                }
                StarRaySwitch { checked: dnsSheet.fakeDnsSel; onToggled: function(v) { dnsSheet.fakeDnsSel = v } }
            }

            Rectangle {
                width: parent.width; height: 44; radius: StarRayTheme.radiusDefault; color: StarRayTheme.primary
                Text { anchors.centerIn: parent; text: "Save Settings"; font.family: StarRayTheme.fontSans; font.pixelSize: 14; font.weight: Font.DemiBold; color: StarRayTheme.textOnPrimary }
                MouseArea {
                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        voidRay.updateDnsAndRouting(
                            dnsPrimaryField.text,
                            dnsSecondaryField.text,
                            dnsSheet.routingSel,
                            parseInt(mtuField.text) || 1500,
                            dnsSheet.ipv6Sel,
                            dnsSheet.sniffSel,
                            dnsSheet.fakeDnsSel)
                        dnsSheet.close()
                    }
                }
            }
        }
    }

    // Connection Logs Popup (exact match to Android LogsSheetContent)
    Popup {
        id: logsSheet
        modal: true
        anchors.centerIn: parent
        width: Math.min(root.width - 32, 540)
        height: Math.min(root.height - 80, 520)
        padding: 20
        background: Rectangle { color: StarRayTheme.surface; radius: StarRayTheme.radiusLg; border.width: 1; border.color: StarRayTheme.outline }

        ColumnLayout {
            anchors.fill: parent
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                Text { text: "Connection Logs"; font.family: StarRayTheme.fontSans; font.pixelSize: 18; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                Item { Layout.fillWidth: true }

                Row {
                    spacing: 12
                    Row {
                        spacing: 4
                        MaterialIcon { anchors.verticalCenter: parent.verticalCenter; name: "content_copy"; iconSize: 16; color: StarRayTheme.primary }
                        Text { anchors.verticalCenter: parent.verticalCenter; text: "Copy"; font.family: StarRayTheme.fontSans; font.pixelSize: 13; font.weight: Font.Medium; color: StarRayTheme.primary }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: voidRay.copyLogsToClipboard() }
                    }
                    Row {
                        spacing: 4
                        MaterialIcon { anchors.verticalCenter: parent.verticalCenter; name: "delete_sweep"; iconSize: 16; color: StarRayTheme.textOnSurfaceVariant }
                        Text { anchors.verticalCenter: parent.verticalCenter; text: "Clear"; font.family: StarRayTheme.fontSans; font.pixelSize: 13; font.weight: Font.Medium; color: StarRayTheme.textOnSurfaceVariant }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: voidRay.clearLogs() }
                    }
                }
            }

            Row {
                spacing: 6
                Repeater {
                    model: ["ERROR", "WARN", "INFO", "DEBUG"]
                    Rectangle {
                        readonly property bool sel: voidRay.logLevel === modelData
                        height: 28; width: lvlLbl.implicitWidth + 20; radius: height / 2
                        color: sel ? StarRayTheme.primaryContainer : StarRayTheme.surfaceContainer
                        border.width: 1; border.color: sel ? StarRayTheme.primary : StarRayTheme.outlineVariant
                        Text { id: lvlLbl; anchors.centerIn: parent; text: modelData; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: parent.sel ? StarRayTheme.textOnPrimaryContainer : StarRayTheme.textOnSurfaceVariant }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: voidRay.setLogLevel(modelData) }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: StarRayTheme.radiusDefault
                color: StarRayTheme.background
                clip: true

                Text {
                    anchors.centerIn: parent
                    visible: voidRay.logCount === 0
                    text: "No log entries recorded yet."
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 14
                    color: StarRayTheme.textOnSurfaceVariant
                }

                ListView {
                    anchors.fill: parent
                    anchors.margins: 12
                    visible: voidRay.logCount > 0
                    model: voidRay.logs
                    spacing: 6
                    clip: true
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: Text {
                        width: ListView.view.width
                        text: modelData.formatted
                        font.family: StarRayTheme.fontMono
                        font.pixelSize: 12
                        wrapMode: Text.WrapAnywhere
                        color: {
                            if (modelData.level === "ERROR") return StarRayTheme.error
                            if (modelData.level === "WARN") return StarRayTheme.warning
                            if (modelData.level === "INFO") return StarRayTheme.primary
                            return StarRayTheme.textOnSurfaceVariant
                        }
                    }
                }
            }
        }
    }

    // About VoidRay Dialog
    Popup {
        id: aboutDialog
        modal: true
        anchors.centerIn: parent
        width: Math.min(root.width - 32, 390)
        padding: 20
        background: Rectangle { color: StarRayTheme.surface; radius: StarRayTheme.radiusLg; border.width: 1; border.color: StarRayTheme.outline }

        Column {
            width: parent.width
            spacing: 12

            Row {
                spacing: 12
                Rectangle {
                    width: 32; height: 32; radius: StarRayTheme.radiusSm; clip: true; color: StarRayTheme.primaryContainer
                    Image { anchors.fill: parent; source: "qrc:/voidray/icons/voidray.png"; fillMode: Image.PreserveAspectCrop; smooth: true }
                }
                Text { anchors.verticalCenter: parent.verticalCenter; text: "VoidRay Desktop"; font.family: StarRayTheme.fontSans; font.pixelSize: 18; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
            }

            Column {
                width: parent.width
                spacing: 6
                Repeater {
                    model: [
                        { k: "App Version", v: voidRay.appVersionText },
                        { k: "Active Engine", v: voidRay.selectedEngine },
                        { k: "Core Version", v: voidRay.coreVersionText },
                        { k: "Platform", v: voidRay.osInfoText }
                    ]
                    RowLayout {
                        width: parent.width
                        Text { text: modelData.k; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                        Item { Layout.fillWidth: true }
                        Text { text: modelData.v; font.family: StarRayTheme.fontMono; font.pixelSize: 12; color: StarRayTheme.textOnSurface; elide: Text.ElideRight; Layout.maximumWidth: 230 }
                    }
                }
            }

            RowLayout {
                width: parent.width
                Text {
                    text: "Reset Defaults"
                    font.family: StarRayTheme.fontSans; font.pixelSize: 13; font.weight: Font.Medium; color: StarRayTheme.error
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { voidRay.resetDefaults(); aboutDialog.close() } }
                }
                Item { Layout.fillWidth: true }
                Text {
                    text: "Close"
                    font.family: StarRayTheme.fontSans; font.pixelSize: 14; font.weight: Font.DemiBold; color: StarRayTheme.primary
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: aboutDialog.close() }
                }
            }
        }
    }

    // Info Dialog
    Popup {
        id: infoDialog
        modal: true
        anchors.centerIn: parent
        width: Math.min(root.width - 32, 360)
        padding: 20
        background: Rectangle { color: StarRayTheme.surface; radius: StarRayTheme.radiusLg; border.width: 1; border.color: StarRayTheme.outline }

        Column {
            width: parent.width
            spacing: 12
            Text { text: root.infoDialogTitle; font.family: StarRayTheme.fontSans; font.pixelSize: 18; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
            Text { width: parent.width; text: root.infoDialogBody; font.family: StarRayTheme.fontSans; font.pixelSize: 14; color: StarRayTheme.textOnSurfaceVariant; wrapMode: Text.WordWrap }
            RowLayout {
                width: parent.width
                Item { Layout.fillWidth: true }
                Text {
                    text: "OK"; font.family: StarRayTheme.fontSans; font.pixelSize: 14; font.weight: Font.DemiBold; color: StarRayTheme.primary
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: infoDialog.close() }
                }
            }
        }
    }
}
