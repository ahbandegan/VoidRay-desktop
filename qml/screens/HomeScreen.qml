import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VoidRay

Flickable {
    id: root
    signal navigateToProfiles()
    signal navigateToStatistics()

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
