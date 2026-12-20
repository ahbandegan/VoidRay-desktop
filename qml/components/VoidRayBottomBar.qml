import QtQuick
import VoidRay

Rectangle {
    id: root
    property int currentTab: 0 // 0=Home, 1=Profiles, 2=Settings
    signal selectTab(int index)

    height: 68
    color: StarRayTheme.surface

    // Top 1px hairline border matching Android VoidRayBottomBar
    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 1
        color: StarRayTheme.outlineVariant
    }

    readonly property var tabs: [
        { label: "Home", selectedIcon: "home", unselectedIcon: "home_outline" },
        { label: "Profiles", selectedIcon: "vpn_key", unselectedIcon: "vpn_key" },
        { label: "Settings", selectedIcon: "settings", unselectedIcon: "settings" }
    ]

    Row {
        anchors.fill: parent
        anchors.leftMargin: StarRayTheme.pageMargin
        anchors.rightMargin: StarRayTheme.pageMargin

        Repeater {
            model: root.tabs

            Item {
                id: tabItem
                width: parent.width / root.tabs.length
                height: parent.height

                readonly property bool selected: root.currentTab === index
                readonly property color contentColor: selected ? StarRayTheme.primary : StarRayTheme.textOnSurfaceVariant

                Column {
                    anchors.centerIn: parent
                    spacing: 4

                    Item {
                        width: 56
                        height: 32
                        anchors.horizontalCenter: parent.horizontalCenter

                        Rectangle {
                            anchors.centerIn: parent
                            width: tabItem.selected ? 56 : 32
                            height: 32
                            radius: 16
                            color: StarRayTheme.primaryContainer
                            opacity: tabItem.selected ? 1.0 : 0.0

                            Behavior on width { NumberAnimation { duration: StarRayTheme.animDuration; easing.type: Easing.OutCubic } }
                            Behavior on opacity { NumberAnimation { duration: StarRayTheme.animDuration } }
                        }

                        MaterialIcon {
                            anchors.centerIn: parent
                            name: tabItem.selected ? modelData.selectedIcon : modelData.unselectedIcon
                            iconSize: 22
                            color: tabItem.contentColor
                        }
                    }

                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: modelData.label
                        font.family: StarRayTheme.fontSans
                        font.pixelSize: 12
                        font.weight: tabItem.selected ? Font.DemiBold : Font.Medium
                        color: tabItem.contentColor
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.selectTab(index)
                }
            }
        }
    }
}
