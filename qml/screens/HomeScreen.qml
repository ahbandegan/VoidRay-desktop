import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VoidRay

Flickable {
    id: root
    signal navigateToProfiles()
    signal navigateToStatistics()
    signal requestCoreInstall(string target)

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

        // Top App Bar (matches Android HomeScreen)
        RowLayout {
            width: parent.width
            height: 60

            Row {
                spacing: StarRayTheme.gutterMd
                Layout.alignment: Qt.AlignVCenter

                Rectangle {
                    width: 36
                    height: 36
                    radius: StarRayTheme.radiusDefault
                    color: StarRayTheme.primaryContainer
                    clip: true

                    Image {
                        anchors.fill: parent
                        source: "qrc:/voidray/icons/voidray.png"
                        fillMode: Image.PreserveAspectCrop
                        smooth: true
                    }
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "VoidRay"
                    font.family: StarRayTheme.fontDisplay
                    font.pixelSize: 24
                    font.weight: Font.DemiBold
                    color: StarRayTheme.textOnBackground
                }
            }

            Item { Layout.fillWidth: true }

            StarRayCircleIconButton {
                iconName: "bar_chart"
                iconColor: StarRayTheme.primary
                onClicked: root.navigateToStatistics()
            }
        }

        // Missing Core Alert Banner (shown whenever the active VPN engine isn't installed yet)
        StarRayCard {
            visible: !voidRay.activeCoreInstalled || voidRay.isInstallingCore
            width: parent.width
            implicitHeight: coreAlertRow.implicitHeight + 24
            containerColor: voidRay.isInstallingCore ? StarRayTheme.primaryContainer : StarRayTheme.warningContainer
            customBorderColor: voidRay.isInstallingCore ? StarRayTheme.primary : StarRayTheme.warning

            RowLayout {
                id: coreAlertRow
                anchors.fill: parent
                anchors.margins: 12
                spacing: StarRayTheme.gutterMd

                MaterialIcon {
                    name: voidRay.isInstallingCore ? "download" : "warning"
                    iconSize: 20
                    color: voidRay.isInstallingCore ? StarRayTheme.primary : StarRayTheme.warning
                }

                Column {
                    Layout.fillWidth: true
                    spacing: 2

                    Text {
                        width: parent.width
                        text: voidRay.isInstallingCore
                            ? "Installing VPN Core..."
                            : (voidRay.selectedEngine === "xray" ? "Xray-core is not installed" : "sing-box is not installed")
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: StarRayTheme.textOnSurface
                        elide: Text.ElideRight
                    }

                    Text {
                        width: parent.width
                        text: voidRay.isInstallingCore
                            ? voidRay.coreInstallStatus
                            : "Download official core binary to connect"
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 11
                        color: StarRayTheme.textOnSurfaceVariant
                        elide: Text.ElideRight
                    }
                }

                Rectangle {
                    height: 32
                    width: installBannerLbl.implicitWidth + 24
                    radius: height / 2
                    color: voidRay.isInstallingCore ? StarRayTheme.surfaceContainer : StarRayTheme.primary

                    Text {
                        id: installBannerLbl
                        anchors.centerIn: parent
                        text: voidRay.isInstallingCore ? "Progress" : "Install"
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        color: voidRay.isInstallingCore ? StarRayTheme.primary : StarRayTheme.textOnPrimary
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.requestCoreInstall("")
                    }
                }
            }
        }

        // Central Connection Control
        Column {
            width: parent.width
            spacing: StarRayTheme.gutterLg
            topPadding: 8
            bottomPadding: 8

            ConnectionStatusPill {
                anchors.horizontalCenter: parent.horizontalCenter
                state: voidRay.connectionState
            }

            CentralPowerButton {
                anchors.horizontalCenter: parent.horizontalCenter
                connectionState: voidRay.connectionState
                onClicked: voidRay.toggleConnection()
            }

            Column {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 4

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "Connection Duration"
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: StarRayTheme.textOnSurfaceVariant
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: voidRay.durationText
                    font.family: StarRayTheme.fontMono
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                    color: StarRayTheme.textOnBackground
                }
            }

            Text {
                visible: voidRay.connectionState === "error" && voidRay.connectionError.length > 0
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: voidRay.connectionError
                font.family: StarRayTheme.fontSans
                font.pixelSize: 12
                color: StarRayTheme.textOnErrorContainer
                wrapMode: Text.WordWrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }

            // Proxy Mode / TUN Mode Switcher
            Column {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 6

                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    height: 40
                    width: modeSegRow.implicitWidth + 8
                    radius: height / 2
                    color: StarRayTheme.surface
                    border.width: 1
                    border.color: StarRayTheme.outline

                    Row {
                        id: modeSegRow
                        anchors.centerIn: parent
                        spacing: 4

                        Repeater {
                            model: [
                                { key: "SYSTEM_PROXY", label: "Proxy Mode", icon: "public" },
                                { key: "TUN", label: "TUN Mode", icon: "verified_user" }
                            ]

                            Rectangle {
                                readonly property bool sel: (modelData.key === "TUN")
                                    ? voidRay.isTunMode
                                    : !voidRay.isTunMode
                                height: 32
                                width: modePillRow.implicitWidth + 24
                                radius: height / 2
                                color: sel ? StarRayTheme.primary : "transparent"

                                Behavior on color { ColorAnimation { duration: StarRayTheme.animDuration } }

                                Row {
                                    id: modePillRow
                                    anchors.centerIn: parent
                                    spacing: 6

                                    MaterialIcon {
                                        anchors.verticalCenter: parent.verticalCenter
                                        name: modelData.icon
                                        iconSize: 15
                                        color: parent.parent.sel ? StarRayTheme.textOnPrimary : StarRayTheme.textOnSurfaceVariant
                                    }

                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: modelData.label
                                        font.family: StarRayTheme.fontSans
                                        font.pixelSize: 13
                                        font.weight: Font.DemiBold
                                        color: parent.parent.sel ? StarRayTheme.textOnPrimary : StarRayTheme.textOnSurfaceVariant
                                    }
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

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: {
                        if (voidRay.isTunMode) {
                            if (voidRay.tunCapabilityGranted) {
                                return "System-wide VPN tunnel • All apps routed"
                            }
                            if (voidRay.isWindows) {
                                return "System-wide VPN tunnel • Administrator rights required"
                            }
                            return voidRay.selectedEngine === "sing-box"
                                ? "System-wide VPN tunnel • One-time admin permission on connect"
                                : "System-wide VPN tunnel • Admin password required on connect"
                        }
                        if (voidRay.proxyMode === "LOCAL_ONLY") {
                            return "Local proxy only • 127.0.0.1:" + voidRay.localSocksPort
                        }
                        return "System HTTP/SOCKS5 proxy • 127.0.0.1:" + voidRay.localSocksPort
                    }
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 11
                    color: voidRay.isTunMode ? StarRayTheme.primary : StarRayTheme.textOnSurfaceVariant
                }
            }
        }

        // Selected Profile Quick Card
        StarRayCard {
            width: parent.width
            implicitHeight: selectedRow.implicitHeight + 32
            clickable: true
            onClicked: root.navigateToProfiles()

            RowLayout {
                id: selectedRow
                anchors.fill: parent
                anchors.margins: StarRayTheme.gutterLg
                spacing: StarRayTheme.gutterMd

                ServerFlagAvatar {
                    countryCode: voidRay.hasSelectedProfile ? (voidRay.selectedProfile.countryCode || "") : ""
                    avatarSize: 40
                }

                Column {
                    Layout.fillWidth: true
                    spacing: 2

                    Text {
                        width: parent.width
                        text: voidRay.hasSelectedProfile ? voidRay.selectedProfile.name : "No Profile Selected"
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        color: StarRayTheme.textOnSurface
                        elide: Text.ElideRight
                    }

                    Text {
                        width: parent.width
                        text: {
                            if (voidRay.hasSelectedProfile) {
                                return voidRay.selectedProfile.protocolDisplay + " • Click to switch profile"
                            }
                            return voidRay.totalProfileCount > 0
                                ? "Click to choose a profile"
                                : "Click to import your first profile"
                        }
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 12
                        color: StarRayTheme.textOnSurfaceVariant
                        elide: Text.ElideRight
                    }
                }

                LatencyPill {
                    visible: voidRay.hasSelectedProfile
                    hasLatency: voidRay.hasSelectedProfile ? Boolean(voidRay.selectedProfile.hasLatency) : false
                    latencyMs: voidRay.hasSelectedProfile ? Number(voidRay.selectedProfile.latencyMs) : -9999
                    latencyText: voidRay.hasSelectedProfile ? String(voidRay.selectedProfile.latencyText || "-- ms") : "-- ms"
                }

                MaterialIcon {
                    name: "chevron_right"
                    iconSize: 20
                    color: StarRayTheme.textOnSurfaceVariant
                }
            }
        }

        // Live Speed Cards (Download & Upload)
        RowLayout {
            width: parent.width
            spacing: StarRayTheme.gutterMd

            StarRayCard {
                Layout.fillWidth: true
                Layout.preferredHeight: 92

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: StarRayTheme.gutterLg

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: "Download"
                            font.family: StarRayTheme.fontSans
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: StarRayTheme.textOnSurfaceVariant
                        }
                        Item { Layout.fillWidth: true }
                        MaterialIcon {
                            name: "arrow_downward"
                            iconSize: 18
                            color: StarRayTheme.primary
                        }
                    }

                    Item { Layout.fillHeight: true }

                    Text {
                        Layout.fillWidth: true
                        text: voidRay.downloadSpeedText
                        font.family: StarRayTheme.fontMono
                        font.pixelSize: 20
                        font.weight: Font.DemiBold
                        color: StarRayTheme.textOnSurface
                        elide: Text.ElideRight
                    }
                }
            }

            StarRayCard {
                Layout.fillWidth: true
                Layout.preferredHeight: 92

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: StarRayTheme.gutterLg

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: "Upload"
                            font.family: StarRayTheme.fontSans
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: StarRayTheme.textOnSurfaceVariant
                        }
                        Item { Layout.fillWidth: true }
                        MaterialIcon {
                            name: "arrow_upward"
                            iconSize: 18
                            color: StarRayTheme.secondary
                        }
                    }

                    Item { Layout.fillHeight: true }

                    Text {
                        Layout.fillWidth: true
                        text: voidRay.uploadSpeedText
                        font.family: StarRayTheme.fontMono
                        font.pixelSize: 20
                        font.weight: Font.DemiBold
                        color: StarRayTheme.textOnSurface
                        elide: Text.ElideRight
                    }
                }
            }
        }

        // Session Traffic Summary Card -> Statistics
        StarRayCard {
            width: parent.width
            implicitHeight: trafficRow.implicitHeight + 32
            clickable: true
            onClicked: root.navigateToStatistics()

            RowLayout {
                id: trafficRow
                anchors.fill: parent
                anchors.margins: StarRayTheme.gutterLg
                spacing: StarRayTheme.gutterMd

                Rectangle {
                    width: 40
                    height: 40
                    radius: StarRayTheme.radiusDefault
                    color: StarRayTheme.primaryContainer

                    MaterialIcon {
                        anchors.centerIn: parent
                        name: "data_usage"
                        iconSize: 20
                        color: StarRayTheme.textOnPrimaryContainer
                    }
                }

                Column {
                    Layout.fillWidth: true
                    spacing: 2

                    Text {
                        text: "Session Traffic"
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        color: StarRayTheme.textOnSurface
                    }

                    Text {
                        width: parent.width
                        text: voidRay.todayTrafficText + " used today • View Statistics"
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 12
                        color: StarRayTheme.textOnSurfaceVariant
                        elide: Text.ElideRight
                    }
                }

                MaterialIcon {
                    name: "arrow_forward"
                    iconSize: 20
                    color: StarRayTheme.textOnSurfaceVariant
                }
            }
        }
    }
}
