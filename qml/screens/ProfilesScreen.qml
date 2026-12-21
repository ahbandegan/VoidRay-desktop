import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import VoidRay

Item {
    id: root

    property var editingProfile: null
    property var deletingProfile: null
    property var deletingSubscription: null

    FileDialog {
        id: fileDialog
        title: "Import Configuration File"
        nameFilters: ["Config files (*.json *.txt *.conf *.yaml *.yml)", "All files (*)"]
        onAccepted: voidRay.importFromFileUrl(selectedFile)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Top Header (matches Android ProfilesScreen)
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 74

            RowLayout {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(parent.width - StarRayTheme.pageMargin * 2, 600)

                Column {
                    Layout.fillWidth: true
                    spacing: 2

                    Text {
                        text: "Profiles"
                        font.family: StarRayTheme.fontDisplay
                        font.pixelSize: 28
                        font.weight: Font.DemiBold
                        color: StarRayTheme.textOnBackground
                    }

                    Text {
                        text: "Saved VPN configurations and subscriptions"
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 12
                        color: StarRayTheme.textOnSurfaceVariant
                    }
                }

                // Overflow Actions Menu Button (matches Android ProfilesScreen MoreVert menu)
                Item {
                    width: 40
                    height: 40

                    StarRayCircleIconButton {
                        anchors.fill: parent
                        buttonSize: 40
                        iconName: "more_vert"
                        iconSize: 20
                        iconColor: StarRayTheme.textOnSurface
                        containerColor: "transparent"
                        onClicked: actionsMenu.open()
                    }

                    Menu {
                        id: actionsMenu
                        width: 214
                        x: parent.width - width
                        y: parent.height + 6
                        topPadding: 6
                        bottomPadding: 6
                        background: Rectangle {
                            color: StarRayTheme.surfaceContainerHigh
                            radius: StarRayTheme.radiusDefault
                            border.width: 1
                            border.color: StarRayTheme.outline
                        }

                        MenuItem {
                            enabled: !voidRay.isTestingAll
                            implicitHeight: 40
                            background: Rectangle {
                                color: parent.highlighted ? StarRayTheme.surfaceContainer : "transparent"
                                radius: StarRayTheme.radiusSm
                            }
                            contentItem: Row {
                                spacing: 10
                                MaterialIcon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: voidRay.isTestingAll ? "sync" : "network_check"
                                    iconSize: 17
                                    color: StarRayTheme.primary
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: voidRay.isTestingAll ? "Testing..." : "Ping All"
                                    font.family: StarRayTheme.fontSans
                                    font.pixelSize: 13
                                    font.weight: Font.Medium
                                    color: StarRayTheme.textOnSurface
                                }
                            }
                            onTriggered: voidRay.pingAllProfiles()
                        }

                        MenuItem {
                            implicitHeight: 40
                            background: Rectangle {
                                color: parent.highlighted ? StarRayTheme.surfaceContainer : "transparent"
                                radius: StarRayTheme.radiusSm
                            }
                            contentItem: Row {
                                spacing: 10
                                MaterialIcon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: "content_paste"
                                    iconSize: 17
                                    color: StarRayTheme.primary
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "Clipboard"
                                    font.family: StarRayTheme.fontSans
                                    font.pixelSize: 13
                                    font.weight: Font.Medium
                                    color: StarRayTheme.textOnSurface
                                }
                            }
                            onTriggered: voidRay.importFromClipboard()
                        }

                        MenuItem {
                            implicitHeight: 40
                            background: Rectangle {
                                color: parent.highlighted ? StarRayTheme.surfaceContainer : "transparent"
                                radius: StarRayTheme.radiusSm
                            }
                            contentItem: Row {
                                spacing: 10
                                MaterialIcon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: "link"
                                    iconSize: 17
                                    color: StarRayTheme.primary
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "Import URL"
                                    font.family: StarRayTheme.fontSans
                                    font.pixelSize: 13
                                    font.weight: Font.Medium
                                    color: StarRayTheme.textOnSurface
                                }
                            }
                            onTriggered: importUrlDialog.open()
                        }

                        MenuItem {
                            implicitHeight: 40
                            background: Rectangle {
                                color: parent.highlighted ? StarRayTheme.surfaceContainer : "transparent"
                                radius: StarRayTheme.radiusSm
                            }
                            contentItem: Row {
                                spacing: 10
                                MaterialIcon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: "upload_file"
                                    iconSize: 17
                                    color: StarRayTheme.primary
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "Import File"
                                    font.family: StarRayTheme.fontSans
                                    font.pixelSize: 13
                                    font.weight: Font.Medium
                                    color: StarRayTheme.textOnSurface
                                }
                            }
                            onTriggered: fileDialog.open()
                        }

                        MenuItem {
                            implicitHeight: 40
                            background: Rectangle {
                                color: parent.highlighted ? StarRayTheme.surfaceContainer : "transparent"
                                radius: StarRayTheme.radiusSm
                            }
                            contentItem: Row {
                                spacing: 10
                                MaterialIcon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: "playlist_add"
                                    iconSize: 17
                                    color: StarRayTheme.primary
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "Add Sub"
                                    font.family: StarRayTheme.fontSans
                                    font.pixelSize: 13
                                    font.weight: Font.Medium
                                    color: StarRayTheme.textOnSurface
                                }
                            }
                            onTriggered: addSubDialog.open()
                        }

                        MenuItem {
                            implicitHeight: 40
                            background: Rectangle {
                                color: parent.highlighted ? StarRayTheme.surfaceContainer : "transparent"
                                radius: StarRayTheme.radiusSm
                            }
                            contentItem: Row {
                                spacing: 10
                                MaterialIcon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: "update"
                                    iconSize: 17
                                    color: StarRayTheme.primary
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "Update Subscriptions"
                                    font.family: StarRayTheme.fontSans
                                    font.pixelSize: 13
                                    font.weight: Font.Medium
                                    color: StarRayTheme.textOnSurface
                                }
                            }
                            onTriggered: voidRay.updateAllSubscriptions(false)
                        }
                    }
                }
            }
        }

        // Scrollable Content
        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: listColumn.implicitHeight + 28
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            Column {
                id: listColumn
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.min(parent.width - StarRayTheme.pageMargin * 2, 600)
                spacing: StarRayTheme.gutterMd

                // Top anchor spacer (quick import actions consolidated into header overflow menu)
                Item {
                    width: parent.width
                    height: StarRayTheme.gutterSm
                }

                // Active Subscription Banners (with Quota Progress Bar)
                Repeater {
                    model: voidRay.subscriptions

                    StarRayCard {
                        width: listColumn.width
                        implicitHeight: subCol.implicitHeight + 32
                        highlighted: Boolean(modelData.isSelectedFilter)
                        containerColor: StarRayTheme.surfaceContainer
                        clickable: true
                        onClicked: {
                            var next = modelData.isSelectedFilter ? "" : modelData.id
                            voidRay.selectedSubscriptionId = next
                        }

                        Column {
                            id: subCol
                            anchors.fill: parent
                            anchors.margins: StarRayTheme.gutterLg
                            spacing: StarRayTheme.gutterMd

                            RowLayout {
                                width: parent.width
                                spacing: StarRayTheme.gutterMd

                                Rectangle {
                                    width: 40
                                    height: 40
                                    radius: StarRayTheme.radiusDefault
                                    color: StarRayTheme.secondaryContainer

                                    MaterialIcon {
                                        anchors.centerIn: parent
                                        name: "cloud_sync"
                                        iconSize: 20
                                        color: StarRayTheme.textOnSecondaryContainer
                                    }
                                }

                                Column {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Text {
                                        width: parent.width
                                        text: modelData.name
                                        font.family: StarRayTheme.fontSans
                                        font.pixelSize: 16
                                        font.weight: Font.DemiBold
                                        color: StarRayTheme.textOnSurface
                                        elide: Text.ElideRight
                                    }

                                    Text {
                                        width: parent.width
                                        text: modelData.countLabel + " • " + modelData.relativeTime
                                        font.family: StarRayTheme.fontSans
                                        font.pixelSize: 12
                                        color: StarRayTheme.textOnSurfaceVariant
                                        elide: Text.ElideRight
                                    }
                                }

                                StarRayCircleIconButton {
                                    buttonSize: 36
                                    iconSize: 18
                                    iconName: modelData.isRefreshing ? "sync" : "refresh"
                                    iconColor: modelData.isRefreshing ? StarRayTheme.primary : StarRayTheme.textOnSurface
                                    onClicked: voidRay.refreshSubscription(modelData.id)
                                }

                                StarRayCircleIconButton {
                                    buttonSize: 36
                                    iconSize: 18
                                    iconName: "delete_outline"
                                    iconColor: StarRayTheme.textOnSurfaceVariant
                                    onClicked: {
                                        root.deletingSubscription = modelData
                                        confirmDeleteDialog.open()
                                    }
                                }
                            }

                            // Quota Progress Bar
                            Column {
                                visible: Boolean(modelData.hasQuota)
                                width: parent.width
                                spacing: 6

                                Rectangle {
                                    width: parent.width
                                    height: 6
                                    radius: 3
                                    color: StarRayTheme.surfaceContainerHigh
                                    clip: true

                                    Rectangle {
                                        width: Math.max(8, parent.width * Math.max(0.02, Number(modelData.quotaFraction)))
                                        height: parent.height
                                        radius: 3
                                        gradient: Gradient {
                                            orientation: Gradient.Horizontal
                                            GradientStop { position: 0.0; color: StarRayTheme.primary }
                                            GradientStop { position: 1.0; color: StarRayTheme.secondary }
                                        }
                                    }
                                }

                                RowLayout {
                                    width: parent.width

                                    Text {
                                        text: modelData.quotaUsedText
                                        font.family: StarRayTheme.fontMono
                                        font.pixelSize: 12
                                        font.weight: Font.Medium
                                        color: StarRayTheme.textOnSurface
                                    }

                                    Item { Layout.fillWidth: true }

                                    Text {
                                        text: modelData.quotaMetaText
                                        font.family: StarRayTheme.fontSans
                                        font.pixelSize: 12
                                        color: StarRayTheme.textOnSurfaceVariant
                                    }
                                }
                            }
                        }
                    }
                }

                // Panel Notices Banner (non-connectable notices separated cleanly)
                StarRayCard {
                    visible: voidRay.noticeProfiles.length > 0
                    width: parent.width
                    implicitHeight: noticesCol.implicitHeight + 20
                    containerColor: StarRayTheme.surfaceContainer

                    Column {
                        id: noticesCol
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        anchors.topMargin: 10
                        anchors.bottomMargin: 10
                        spacing: 4

                        Repeater {
                            model: voidRay.noticeProfiles

                            RowLayout {
                                width: noticesCol.width
                                spacing: 8

                                MaterialIcon {
                                    name: "info"
                                    iconSize: 15
                                    color: StarRayTheme.primary
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.name
                                    font.family: StarRayTheme.fontSans
                                    font.pixelSize: 12
                                    color: StarRayTheme.textOnSurfaceVariant
                                    wrapMode: Text.WordWrap
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }
                }

                // Search Bar
                Rectangle {
                    visible: voidRay.totalProfileCount > 0
                    width: parent.width
                    height: 44
                    radius: StarRayTheme.radiusMd
                    color: StarRayTheme.surface
                    border.width: 1
                    border.color: searchInput.activeFocus ? StarRayTheme.primary : StarRayTheme.outlineVariant

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 8

                        MaterialIcon {
                            name: "search"
                            iconSize: 20
                            color: StarRayTheme.textOnSurfaceVariant
                        }

                        TextInput {
                            id: searchInput
                            Layout.fillWidth: true
                            color: StarRayTheme.textOnSurface
                            selectionColor: StarRayTheme.primaryContainer
                            selectedTextColor: StarRayTheme.textOnPrimaryContainer
                            font.family: StarRayTheme.fontSans
                            font.pixelSize: 14
                            text: voidRay.searchQuery
                            onTextEdited: voidRay.searchQuery = text

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "Search country, profile, or protocol..."
                                color: StarRayTheme.textOnSurfaceVariant
                                font: searchInput.font
                                visible: searchInput.text.length === 0
                            }
                        }

                        MaterialIcon {
                            visible: searchInput.text.length > 0
                            name: "close"
                            iconSize: 18
                            color: StarRayTheme.textOnSurfaceVariant

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    searchInput.text = ""
                                    voidRay.searchQuery = ""
                                }
                            }
                        }
                    }
                }

                // Filter & Sort Row
                Flickable {
                    visible: voidRay.totalProfileCount > 0
                    width: parent.width
                    height: 34
                    contentWidth: filterRow.implicitWidth
                    contentHeight: height
                    clip: true

                    Row {
                        id: filterRow
                        spacing: 8
                        anchors.verticalCenter: parent.verticalCenter

                        // Sort Toggle Chip
                        Rectangle {
                            readonly property bool isFastest: voidRay.sortMode === "fastest"
                            height: 30
                            width: sortContent.implicitWidth + 24
                            radius: height / 2
                            color: isFastest ? StarRayTheme.primaryContainer : StarRayTheme.surface
                            border.width: 1
                            border.color: isFastest ? StarRayTheme.primary : StarRayTheme.outlineVariant

                            Row {
                                id: sortContent
                                anchors.centerIn: parent
                                spacing: 4
                                MaterialIcon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: parent.parent.isFastest ? "bolt" : "sort"
                                    iconSize: 15
                                    color: parent.parent.isFastest ? StarRayTheme.textOnPrimaryContainer : StarRayTheme.textOnSurfaceVariant
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: voidRay.sortModeLabel
                                    font.family: StarRayTheme.fontSans
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                    color: parent.parent.isFastest ? StarRayTheme.textOnPrimaryContainer : StarRayTheme.textOnSurface
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: voidRay.toggleSortMode()
                            }
                        }

                        // Subscription Filter Chips
                        Rectangle {
                            visible: voidRay.subscriptions.length > 0
                            readonly property bool sel: voidRay.selectedSubscriptionId === ""
                            height: 30
                            width: allChipTxt.implicitWidth + 24
                            radius: height / 2
                            color: sel ? StarRayTheme.secondaryContainer : StarRayTheme.surface
                            border.width: 1
                            border.color: sel ? StarRayTheme.secondary : StarRayTheme.outlineVariant

                            Text {
                                id: allChipTxt
                                anchors.centerIn: parent
                                text: "All"
                                font.family: StarRayTheme.fontSans
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                color: parent.sel ? StarRayTheme.textOnSecondaryContainer : StarRayTheme.textOnSurfaceVariant
                            }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: voidRay.selectedSubscriptionId = "" }
                        }

                        Repeater {
                            model: voidRay.subscriptions
                            Rectangle {
                                readonly property bool sel: voidRay.selectedSubscriptionId === modelData.id
                                height: 30
                                width: subChipTxt.implicitWidth + 24
                                radius: height / 2
                                color: sel ? StarRayTheme.secondaryContainer : StarRayTheme.surface
                                border.width: 1
                                border.color: sel ? StarRayTheme.secondary : StarRayTheme.outlineVariant

                                Text {
                                    id: subChipTxt
                                    anchors.centerIn: parent
                                    text: modelData.name
                                    font.family: StarRayTheme.fontSans
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                    color: parent.sel ? StarRayTheme.textOnSecondaryContainer : StarRayTheme.textOnSurfaceVariant
                                }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: voidRay.selectedSubscriptionId = modelData.id }
                            }
                        }

                        Rectangle {
                            visible: voidRay.subscriptions.length > 0
                            readonly property bool sel: voidRay.selectedSubscriptionId === "__manual__"
                            height: 30
                            width: manChipTxt.implicitWidth + 24
                            radius: height / 2
                            color: sel ? StarRayTheme.secondaryContainer : StarRayTheme.surface
                            border.width: 1
                            border.color: sel ? StarRayTheme.secondary : StarRayTheme.outlineVariant

                            Text {
                                id: manChipTxt
                                anchors.centerIn: parent
                                text: "Manual"
                                font.family: StarRayTheme.fontSans
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                color: parent.sel ? StarRayTheme.textOnSecondaryContainer : StarRayTheme.textOnSurfaceVariant
                            }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: voidRay.selectedSubscriptionId = "__manual__" }
                        }
                    }
                }

                // Saved Configurations Header
                RowLayout {
                    width: parent.width
                    height: 28

                    Text {
                        text: "Saved Configurations"
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        color: StarRayTheme.textOnSurface
                    }

                    Item { Layout.fillWidth: true }

                    Text {
                        text: voidRay.profiles.length === 1 ? "1 config" : (voidRay.profiles.length + " configs")
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        color: StarRayTheme.textOnSurfaceVariant
                    }
                }

                // Empty States
                StarRayEmptyStateCard {
                    visible: voidRay.totalProfileCount === 0
                    width: parent.width
                    iconName: "vpn_key"
                    title: "No Configurations Saved"
                    subtitle: "Import directly from clipboard (subscription URL, share links, Base64, or JSON) or pick a config file."
                    actionLabel: "Import from Clipboard"
                    onActionClicked: {
                        if (voidRay.readClipboardText().trim().length === 0) {
                            importUrlDialog.open()
                        } else {
                            voidRay.importFromClipboard()
                        }
                    }
                }

                StarRayEmptyStateCard {
                    visible: voidRay.totalProfileCount > 0 && voidRay.profiles.length === 0
                    width: parent.width
                    iconName: "search"
                    title: "No Matching Configs"
                    subtitle: "Try clearing your search or switching the subscription filter."
                }

                // Compact Profile Cards (exact match to Android CompactProfileCard)
                Repeater {
                    model: voidRay.profiles

                    StarRayCard {
                        id: profCard
                        width: listColumn.width
                        implicitHeight: cardRow.implicitHeight + 24
                        highlighted: Boolean(modelData.isSelected)
                        clickable: true
                        onClicked: voidRay.selectProfile(modelData.id)

                        RowLayout {
                            id: cardRow
                            anchors.fill: parent
                            anchors.leftMargin: 14
                            anchors.rightMargin: 10
                            anchors.topMargin: 12
                            anchors.bottomMargin: 12
                            spacing: StarRayTheme.gutterMd

                            ServerFlagAvatar {
                                countryCode: modelData.countryCode || ""
                                avatarSize: 38
                            }

                            Column {
                                Layout.fillWidth: true
                                spacing: 4

                                RowLayout {
                                    width: parent.width
                                    spacing: 6

                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.name
                                        font.family: StarRayTheme.fontSans
                                        font.pixelSize: 14
                                        font.weight: Font.DemiBold
                                        color: StarRayTheme.textOnSurface
                                        elide: Text.ElideRight
                                    }

                                    Text {
                                        visible: Boolean(modelData.isSelected)
                                        text: "Active"
                                        font.family: StarRayTheme.fontSans
                                        font.pixelSize: 11
                                        font.weight: Font.Medium
                                        color: StarRayTheme.primary
                                    }
                                }

                                Row {
                                    spacing: 6
                                    ProtocolBadge {
                                        protocol: modelData.protocol
                                        displayText: modelData.protocolDisplay
                                    }
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: modelData.transportSummary
                                        font.family: StarRayTheme.fontSans
                                        font.pixelSize: 12
                                        color: StarRayTheme.textOnSurfaceVariant
                                    }
                                }

                                Text {
                                    width: parent.width
                                    text: modelData.serverAddress + ":" + modelData.serverPort
                                    font.family: StarRayTheme.fontMono
                                    font.pixelSize: 12
                                    color: Qt.rgba(148/255, 163/255, 184/255, 0.8)
                                    elide: Text.ElideRight
                                }
                            }

                            // Right Column: Latency + Pin + Overflow Menu
                            Column {
                                spacing: 4
                                Layout.alignment: Qt.AlignVCenter

                                Rectangle {
                                    anchors.right: parent.right
                                    height: 22
                                    width: Math.max(46, pingTxt.implicitWidth + 12)
                                    radius: StarRayTheme.radiusSm
                                    color: pingHover.containsMouse ? StarRayTheme.surfaceContainerHigh : "transparent"

                                    Text {
                                        id: pingTxt
                                        anchors.centerIn: parent
                                        text: modelData.isPinging ? "..." : modelData.latencyText
                                        font.family: StarRayTheme.fontMono
                                        font.pixelSize: 12
                                        font.weight: Font.Medium
                                        color: modelData.isPinging
                                            ? StarRayTheme.primary
                                            : StarRayTheme.latencyColor(Boolean(modelData.hasLatency), Number(modelData.latencyMs))
                                    }

                                    MouseArea {
                                        id: pingHover
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: voidRay.pingProfile(modelData.id)
                                    }
                                }

                                Row {
                                    anchors.right: parent.right
                                    spacing: 2

                                    // Favorite Star Button
                                    Item {
                                        width: 30
                                        height: 30
                                        MaterialIcon {
                                            anchors.centerIn: parent
                                            name: modelData.isFavorite ? "star" : "star_outline"
                                            iconSize: 18
                                            color: modelData.isFavorite ? StarRayTheme.primary : StarRayTheme.textOnSurfaceVariant
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: voidRay.toggleFavorite(modelData.id)
                                        }
                                    }

                                    // Overflow Menu Button
                                    Item {
                                        width: 30
                                        height: 30
                                        MaterialIcon {
                                            anchors.centerIn: parent
                                            name: "more_vert"
                                            iconSize: 18
                                            color: StarRayTheme.textOnSurfaceVariant
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: profMenu.open()
                                        }

                                        Menu {
                                            id: profMenu
                                            width: 164
                                            background: Rectangle {
                                                color: StarRayTheme.surfaceContainerHigh
                                                radius: StarRayTheme.radiusDefault
                                                border.width: 1
                                                border.color: StarRayTheme.outline
                                            }

                                            MenuItem {
                                                text: "Test Ping"
                                                contentItem: Row {
                                                    spacing: 10
                                                    MaterialIcon { anchors.verticalCenter: parent.verticalCenter; name: "network_check"; iconSize: 17; color: StarRayTheme.textOnSurface }
                                                    Text { anchors.verticalCenter: parent.verticalCenter; text: "Test Ping"; font.family: StarRayTheme.fontSans; font.pixelSize: 13; color: StarRayTheme.textOnSurface }
                                                }
                                                onTriggered: voidRay.pingProfile(modelData.id)
                                            }
                                            MenuItem {
                                                text: "Copy Config"
                                                contentItem: Row {
                                                    spacing: 10
                                                    MaterialIcon { anchors.verticalCenter: parent.verticalCenter; name: "content_copy"; iconSize: 17; color: StarRayTheme.textOnSurface }
                                                    Text { anchors.verticalCenter: parent.verticalCenter; text: "Copy Config"; font.family: StarRayTheme.fontSans; font.pixelSize: 13; color: StarRayTheme.textOnSurface }
                                                }
                                                onTriggered: voidRay.copyProfileConfig(modelData.id)
                                            }
                                            MenuItem {
                                                text: "Edit"
                                                contentItem: Row {
                                                    spacing: 10
                                                    MaterialIcon { anchors.verticalCenter: parent.verticalCenter; name: "edit"; iconSize: 17; color: StarRayTheme.textOnSurface }
                                                    Text { anchors.verticalCenter: parent.verticalCenter; text: "Edit"; font.family: StarRayTheme.fontSans; font.pixelSize: 13; color: StarRayTheme.textOnSurface }
                                                }
                                                onTriggered: {
                                                    root.editingProfile = modelData
                                                    editNameField.text = modelData.name
                                                    editHostField.text = modelData.serverAddress
                                                    editPortField.text = String(modelData.serverPort)
                                                    editProfileDialog.open()
                                                }
                                            }
                                            MenuItem {
                                                text: "Delete"
                                                contentItem: Row {
                                                    spacing: 10
                                                    MaterialIcon { anchors.verticalCenter: parent.verticalCenter; name: "delete"; iconSize: 17; color: StarRayTheme.error }
                                                    Text { anchors.verticalCenter: parent.verticalCenter; text: "Delete"; font.family: StarRayTheme.fontSans; font.pixelSize: 13; color: StarRayTheme.error }
                                                }
                                                onTriggered: {
                                                    root.deletingProfile = modelData
                                                    root.deletingSubscription = null
                                                    confirmDeleteDialog.open()
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // =========================================================================
    // Dialogs (StarRay Dark Styled)
    // =========================================================================

    // Import URL / Config Dialog
    Popup {
        id: importUrlDialog
        modal: true
        focus: true
        anchors.centerIn: Overlay.overlay
        width: Math.min((parent ? parent.width : 460) - 32, 420)
        padding: 20
        Overlay.modal: Rectangle { color: "#B3050810" }
        background: Rectangle {
            color: StarRayTheme.surface
            radius: StarRayTheme.radiusLg
            border.width: 1
            border.color: StarRayTheme.outline
        }
        onOpened: {
            importNameField.text = ""
            importRawField.text = ""
            importRawField.focusInput()
        }

        Column {
            width: parent.width
            spacing: 12

            RowLayout {
                width: parent.width
                Text {
                    text: "Import Configuration"
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                    color: StarRayTheme.textOnSurface
                }
                Item { Layout.fillWidth: true }
                Text {
                    text: "Paste"
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    color: StarRayTheme.primary
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            var clip = voidRay.readClipboardText()
                            if (clip.trim().length > 0) importRawField.text = clip
                        }
                    }
                }
            }

            Text {
                width: parent.width
                text: "Supports subscription URLs (https://), vless://, vmess://, trojan://, ss://, hy2://, tuic://, wg://, Base64 lists, or raw JSON."
                font.family: StarRayTheme.fontSans
                font.pixelSize: 12
                color: StarRayTheme.textOnSurfaceVariant
                wrapMode: Text.WordWrap
            }

            StarRayTextField {
                id: importNameField
                width: parent.width
                label: "Profile Name (Optional)"
                placeholderText: "e.g. Frankfurt VLESS"
            }

            StarRayTextField {
                id: importRawField
                width: parent.width
                label: "Share Link or JSON"
                placeholderText: "Paste link, subscription URL, or JSON..."
                multiline: true
            }

            RowLayout {
                width: parent.width
                Item { Layout.fillWidth: true }
                Rectangle {
                    height: 38; width: 80; radius: StarRayTheme.radiusDefault; color: "transparent"
                    Text { anchors.centerIn: parent; text: "Cancel"; font.family: StarRayTheme.fontSans; font.pixelSize: 14; color: StarRayTheme.textOnSurfaceVariant }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: importUrlDialog.close() }
                }
                Rectangle {
                    height: 38; width: 92; radius: StarRayTheme.radiusDefault; color: StarRayTheme.primary
                    Text { anchors.centerIn: parent; text: "Import"; font.family: StarRayTheme.fontSans; font.pixelSize: 14; font.weight: Font.DemiBold; color: StarRayTheme.textOnPrimary }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            voidRay.importSmart(importRawField.text, importNameField.text)
                            importUrlDialog.close()
                        }
                    }
                }
            }
        }
    }

    // Add Subscription Dialog
    Popup {
        id: addSubDialog
        modal: true
        focus: true
        anchors.centerIn: Overlay.overlay
        width: Math.min((parent ? parent.width : 460) - 32, 420)
        padding: 20
        property bool autoUpdate: true
        Overlay.modal: Rectangle { color: "#B3050810" }
        background: Rectangle {
            color: StarRayTheme.surface
            radius: StarRayTheme.radiusLg
            border.width: 1
            border.color: StarRayTheme.outline
        }
        onOpened: {
            subNameField.text = ""
            subUrlField.text = ""
            autoUpdate = true
            subUrlField.focusInput()
        }

        Column {
            width: parent.width
            spacing: 12

            RowLayout {
                width: parent.width
                Text {
                    text: "Add Subscription"
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                    color: StarRayTheme.textOnSurface
                }
                Item { Layout.fillWidth: true }
                Text {
                    text: "Paste"
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    color: StarRayTheme.primary
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            var clip = voidRay.readClipboardText().trim()
                            if (clip.length > 0) subUrlField.text = clip
                        }
                    }
                }
            }

            StarRayTextField {
                id: subNameField
                width: parent.width
                label: "Subscription Name"
                placeholderText: "e.g. VoidRay Cloud Sync"
            }

            StarRayTextField {
                id: subUrlField
                width: parent.width
                label: "Subscription URL"
                placeholderText: "https://..."
            }

            RowLayout {
                width: parent.width
                Column {
                    Layout.fillWidth: true
                    Text { text: "Auto Update"; font.family: StarRayTheme.fontSans; font.pixelSize: 14; font.weight: Font.Medium; color: StarRayTheme.textOnSurface }
                    Text { text: "Sync servers automatically every 24h"; font.family: StarRayTheme.fontSans; font.pixelSize: 12; color: StarRayTheme.textOnSurfaceVariant }
                }
                StarRaySwitch {
                    checked: addSubDialog.autoUpdate
                    onToggled: function(v) { addSubDialog.autoUpdate = v }
                }
            }

            RowLayout {
                width: parent.width
                Item { Layout.fillWidth: true }
                Rectangle {
                    height: 38; width: 80; radius: StarRayTheme.radiusDefault; color: "transparent"
                    Text { anchors.centerIn: parent; text: "Cancel"; font.family: StarRayTheme.fontSans; font.pixelSize: 14; color: StarRayTheme.textOnSurfaceVariant }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: addSubDialog.close() }
                }
                Rectangle {
                    height: 38; width: 112; radius: StarRayTheme.radiusDefault; color: StarRayTheme.primary
                    Text { anchors.centerIn: parent; text: "Add & Sync"; font.family: StarRayTheme.fontSans; font.pixelSize: 14; font.weight: Font.DemiBold; color: StarRayTheme.textOnPrimary }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            voidRay.addSubscription(subNameField.text, subUrlField.text, addSubDialog.autoUpdate)
                            addSubDialog.close()
                        }
                    }
                }
            }
        }
    }

    // Edit Profile Dialog
    Popup {
        id: editProfileDialog
        modal: true
        focus: true
        anchors.centerIn: Overlay.overlay
        width: Math.min((parent ? parent.width : 460) - 32, 400)
        padding: 20
        Overlay.modal: Rectangle { color: "#B3050810" }
        background: Rectangle {
            color: StarRayTheme.surface
            radius: StarRayTheme.radiusLg
            border.width: 1
            border.color: StarRayTheme.outline
        }

        Column {
            width: parent.width
            spacing: 12

            Text {
                text: "Edit Profile"
                font.family: StarRayTheme.fontSans
                font.pixelSize: 18
                font.weight: Font.DemiBold
                color: StarRayTheme.textOnSurface
            }

            StarRayTextField { id: editNameField; width: parent.width; label: "Display Name" }
            StarRayTextField { id: editHostField; width: parent.width; label: "Server Host" }
            StarRayTextField { id: editPortField; width: parent.width; label: "Port" }

            RowLayout {
                width: parent.width
                Item { Layout.fillWidth: true }
                Rectangle {
                    height: 38; width: 80; radius: StarRayTheme.radiusDefault; color: "transparent"
                    Text { anchors.centerIn: parent; text: "Cancel"; font.family: StarRayTheme.fontSans; font.pixelSize: 14; color: StarRayTheme.textOnSurfaceVariant }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: editProfileDialog.close() }
                }
                Rectangle {
                    height: 38; width: 84; radius: StarRayTheme.radiusDefault; color: StarRayTheme.primary
                    Text { anchors.centerIn: parent; text: "Save"; font.family: StarRayTheme.fontSans; font.pixelSize: 14; font.weight: Font.DemiBold; color: StarRayTheme.textOnPrimary }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (root.editingProfile) {
                                var p = parseInt(editPortField.text) || root.editingProfile.serverPort
                                voidRay.updateProfile(root.editingProfile.id, editNameField.text, editHostField.text, p)
                            }
                            editProfileDialog.close()
                        }
                    }
                }
            }
        }
    }

    // Confirm Delete Dialog
    Popup {
        id: confirmDeleteDialog
        modal: true
        focus: true
        anchors.centerIn: Overlay.overlay
        width: Math.min((parent ? parent.width : 460) - 32, 380)
        padding: 20
        Overlay.modal: Rectangle { color: "#B3050810" }
        background: Rectangle {
            color: StarRayTheme.surface
            radius: StarRayTheme.radiusLg
            border.width: 1
            border.color: StarRayTheme.outline
        }

        Column {
            width: parent.width
            spacing: 14

            Text {
                text: root.deletingSubscription ? "Remove Subscription" : "Delete Profile"
                font.family: StarRayTheme.fontSans
                font.pixelSize: 18
                font.weight: Font.DemiBold
                color: StarRayTheme.textOnSurface
            }

            Text {
                width: parent.width
                text: root.deletingSubscription
                    ? ("Remove '" + root.deletingSubscription.name + "' and its synced profiles?")
                    : (root.deletingProfile ? ("Remove '" + root.deletingProfile.name + "'? If connected, VoidRay will disconnect first.") : "")
                font.family: StarRayTheme.fontSans
                font.pixelSize: 14
                color: StarRayTheme.textOnSurfaceVariant
                wrapMode: Text.WordWrap
            }

            RowLayout {
                width: parent.width
                Item { Layout.fillWidth: true }
                Rectangle {
                    height: 38; width: 80; radius: StarRayTheme.radiusDefault; color: "transparent"
                    Text { anchors.centerIn: parent; text: "Cancel"; font.family: StarRayTheme.fontSans; font.pixelSize: 14; color: StarRayTheme.textOnSurfaceVariant }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: confirmDeleteDialog.close() }
                }
                Rectangle {
                    height: 38; width: 88; radius: StarRayTheme.radiusDefault; color: StarRayTheme.error
                    Text { anchors.centerIn: parent; text: "Delete"; font.family: StarRayTheme.fontSans; font.pixelSize: 14; font.weight: Font.DemiBold; color: StarRayTheme.textOnError }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (root.deletingSubscription) {
                                voidRay.deleteSubscription(root.deletingSubscription.id)
                                root.deletingSubscription = null
                            } else if (root.deletingProfile) {
                                voidRay.deleteProfile(root.deletingProfile.id)
                                root.deletingProfile = null
                            }
                            confirmDeleteDialog.close()
                        }
                    }
                }
            }
        }
    }
}
