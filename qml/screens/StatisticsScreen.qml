import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VoidRay

Flickable {
    id: root
    signal navigateBack()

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

        // Contextual Header (matches Android StatisticsScreen)
        RowLayout {
            width: parent.width
            height: 64

            Row {
                spacing: StarRayTheme.gutterMd
                Layout.alignment: Qt.AlignVCenter

                StarRayCircleIconButton {
                    iconName: "arrow_back"
                    onClicked: root.navigateBack()
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Statistics"
                    font.family: StarRayTheme.fontDisplay
                    font.pixelSize: 28
                    font.weight: Font.DemiBold
                    color: StarRayTheme.textOnBackground
                }
            }

            Item { Layout.fillWidth: true }

            // Range Cycle Chip (7 Days / 30 Days / All Time)
            Rectangle {
                height: 30
                width: rangeLbl.implicitWidth + 24
                radius: height / 2
                color: rangeMouse.containsMouse ? Qt.lighter(StarRayTheme.primaryContainer, 1.15) : StarRayTheme.primaryContainer
                border.width: 1
                border.color: StarRayTheme.primary

                Text {
                    id: rangeLbl
                    anchors.centerIn: parent
                    text: voidRay.statsRangeLabel
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: StarRayTheme.textOnPrimaryContainer
                }

                MouseArea {
                    id: rangeMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: voidRay.cycleStatsRange()
                }
            }
        }

        // Current Speeds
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
                            Layout.fillWidth: true
                            text: "Current Download"
                            font.family: StarRayTheme.fontSans
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: StarRayTheme.textOnSurfaceVariant
                            elide: Text.ElideRight
                        }
                        MaterialIcon {
                            name: "arrow_downward"
                            iconSize: 18
                            color: StarRayTheme.primary
                        }
                    }

                    Item { Layout.fillHeight: true }

                    Text {
                        text: voidRay.downloadSpeedText
                        font.family: StarRayTheme.fontMono
                        font.pixelSize: 20
                        font.weight: Font.DemiBold
                        color: StarRayTheme.textOnSurface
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
                            Layout.fillWidth: true
                            text: "Current Upload"
                            font.family: StarRayTheme.fontSans
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: StarRayTheme.textOnSurfaceVariant
                            elide: Text.ElideRight
                        }
                        MaterialIcon {
                            name: "arrow_upward"
                            iconSize: 18
                            color: StarRayTheme.secondary
                        }
                    }

                    Item { Layout.fillHeight: true }

                    Text {
                        text: voidRay.uploadSpeedText
                        font.family: StarRayTheme.fontMono
                        font.pixelSize: 20
                        font.weight: Font.DemiBold
                        color: StarRayTheme.textOnSurface
                    }
                }
            }
        }

        // Totals & Usage 2x2 Grid
        Column {
            width: parent.width
            spacing: StarRayTheme.gutterMd

            RowLayout {
                width: parent.width
                spacing: StarRayTheme.gutterMd

                StarRayCard {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 100
                    Column {
                        anchors.fill: parent
                        anchors.margins: StarRayTheme.gutterLg
                        spacing: 4
                        Text { text: "Total Download"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; font.weight: Font.Medium; color: StarRayTheme.textOnSurfaceVariant }
                        Text { text: voidRay.statsTotalDownloadText; font.family: StarRayTheme.fontMono; font.pixelSize: 20; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                        Text { text: voidRay.statsRangeSubtitle; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                    }
                }

                StarRayCard {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 100
                    Column {
                        anchors.fill: parent
                        anchors.margins: StarRayTheme.gutterLg
                        spacing: 4
                        Text { text: "Total Upload"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; font.weight: Font.Medium; color: StarRayTheme.textOnSurfaceVariant }
                        Text { text: voidRay.statsTotalUploadText; font.family: StarRayTheme.fontMono; font.pixelSize: 20; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                        Text { text: voidRay.statsRangeSubtitle; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                    }
                }
            }

            RowLayout {
                width: parent.width
                spacing: StarRayTheme.gutterMd

                StarRayCard {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 100
                    Column {
                        anchors.fill: parent
                        anchors.margins: StarRayTheme.gutterLg
                        spacing: 4
                        Text { text: "Data Usage"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; font.weight: Font.Medium; color: StarRayTheme.textOnSurfaceVariant }
                        Text { text: voidRay.statsCombinedBytesText; font.family: StarRayTheme.fontMono; font.pixelSize: 20; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                        Text { text: "Combined traffic"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                    }
                }

                StarRayCard {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 100
                    Column {
                        anchors.fill: parent
                        anchors.margins: StarRayTheme.gutterLg
                        spacing: 4
                        Text { text: "Connection Duration"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; font.weight: Font.Medium; color: StarRayTheme.textOnSurfaceVariant }
                        Text { text: voidRay.durationText; font.family: StarRayTheme.fontMono; font.pixelSize: 20; font.weight: Font.DemiBold; color: StarRayTheme.textOnSurface }
                        Text { text: voidRay.statsPeriodDurationText + " total"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                    }
                }
            }
        }

        // 7-Day Traffic History Bar Chart Card
        StarRayCard {
            width: parent.width
            implicitHeight: chartCol.implicitHeight + 32

            Column {
                id: chartCol
                anchors.fill: parent
                anchors.margins: StarRayTheme.gutterLg
                spacing: StarRayTheme.gutterMd

                RowLayout {
                    width: parent.width

                    Column {
                        Layout.fillWidth: true
                        Text {
                            text: "Traffic History"
                            font.family: StarRayTheme.fontSans
                            font.pixelSize: 16
                            font.weight: Font.DemiBold
                            color: StarRayTheme.textOnSurface
                        }
                        Text {
                            text: "Daily download and upload volume"
                            font.family: StarRayTheme.fontSans
                            font.pixelSize: 12
                            color: StarRayTheme.textOnSurfaceVariant
                        }
                    }

                    Row {
                        spacing: 12
                        Row {
                            spacing: 4
                            Rectangle { width: 10; height: 10; radius: 5; color: StarRayTheme.primary; anchors.verticalCenter: parent.verticalCenter }
                            Text { text: "Down"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                        }
                        Row {
                            spacing: 4
                            Rectangle { width: 10; height: 10; radius: 5; color: StarRayTheme.secondary; anchors.verticalCenter: parent.verticalCenter }
                            Text { text: "Up"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                        }
                    }
                }

                // 7-Day Bar Area
                Row {
                    width: parent.width
                    height: 132
                    topPadding: 12
                    bottomPadding: 8

                    Repeater {
                        model: voidRay.statsDailyBars

                        Item {
                            width: parent.width / 7
                            height: parent.height - 20

                            readonly property double downFrac: modelData.downFraction || 0
                            readonly property double upFrac: modelData.upFraction || 0
                            readonly property int downH: (modelData.downloadBytes > 0) ? Math.max(8, Math.round(112 * downFrac)) : 4
                            readonly property int upH: (modelData.uploadBytes > 0) ? Math.max(6, Math.round(112 * upFrac)) : 4

                            Row {
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.bottom: parent.bottom
                                spacing: 4

                                Rectangle {
                                    width: 10
                                    height: downH
                                    radius: 4
                                    anchors.bottom: parent.bottom
                                    color: (modelData.downloadBytes > 0) ? StarRayTheme.primary : StarRayTheme.surfaceContainerHigh
                                }

                                Rectangle {
                                    width: 10
                                    height: upH
                                    radius: 4
                                    anchors.bottom: parent.bottom
                                    color: (modelData.uploadBytes > 0) ? StarRayTheme.secondary : StarRayTheme.surfaceContainerHigh
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    width: parent.width
                    height: 1
                    color: StarRayTheme.outlineVariant
                }

                // Day Labels
                Row {
                    width: parent.width
                    Repeater {
                        model: voidRay.statsDailyBars
                        Text {
                            width: parent.width / 7
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData.dayLabel
                            font.family: StarRayTheme.fontSans
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: modelData.isToday ? StarRayTheme.primary : StarRayTheme.textOnSurfaceVariant
                        }
                    }
                }
            }
        }

        // Recent Sessions Card
        StarRayCard {
            visible: voidRay.statsRecentSessions.length > 0
            width: parent.width
            implicitHeight: sessionsCol.implicitHeight

            Column {
                id: sessionsCol
                width: parent.width

                RowLayout {
                    width: parent.width - 32
                    anchors.horizontalCenter: parent.horizontalCenter
                    height: 54

                    Text {
                        text: "Recent Sessions"
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        color: StarRayTheme.textOnSurface
                    }

                    Item { Layout.fillWidth: true }

                    Rectangle {
                        height: 28
                        width: clearRow.implicitWidth + 20
                        radius: StarRayTheme.radiusSm
                        color: clearMouse.containsMouse ? StarRayTheme.surfaceContainerHigh : StarRayTheme.surfaceContainer
                        border.width: 1
                        border.color: StarRayTheme.outlineVariant

                        Row {
                            id: clearRow
                            anchors.centerIn: parent
                            spacing: 4
                            MaterialIcon { name: "delete_sweep"; iconSize: 16; color: StarRayTheme.textOnSurfaceVariant }
                            Text { text: "Clear"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; font.weight: Font.Medium; color: StarRayTheme.textOnSurfaceVariant }
                        }

                        MouseArea {
                            id: clearMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: voidRay.clearTrafficHistory()
                        }
                    }
                }

                Repeater {
                    model: voidRay.statsRecentSessions

                    Column {
                        width: parent.width

                        Rectangle { width: parent.width; height: 1; color: StarRayTheme.outlineVariant }

                        RowLayout {
                            width: parent.width - 32
                            anchors.horizontalCenter: parent.horizontalCenter
                            height: 58

                            Column {
                                Layout.fillWidth: true
                                spacing: 2
                                Text {
                                    width: parent.width
                                    text: modelData.profileName
                                    font.family: StarRayTheme.fontSans
                                    font.pixelSize: 14
                                    font.weight: Font.Medium
                                    color: StarRayTheme.textOnSurface
                                    elide: Text.ElideRight
                                }
                                Text {
                                    text: modelData.durationText + " • " + modelData.engineKey
                                    font.family: StarRayTheme.fontSans
                                    font.pixelSize: 12
                                    color: StarRayTheme.textOnSurfaceVariant
                                }
                            }

                            Text {
                                text: modelData.totalBytesText
                                font.family: StarRayTheme.fontMono
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                color: StarRayTheme.primary
                            }
                        }
                    }
                }
            }
        }
    }
}
