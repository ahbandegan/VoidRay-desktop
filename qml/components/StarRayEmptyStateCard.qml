import QtQuick
import VoidRay

StarRayCard {
    id: root
    property string iconName: "vpn_key"
    property string title: ""
    property string subtitle: ""
    property string actionLabel: ""
    signal actionClicked()

    implicitHeight: col.implicitHeight + 48

    Column {
        id: col
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.margins: StarRayTheme.gutterXl
        spacing: StarRayTheme.gutterSm

        Rectangle {
            width: 48
            height: 48
            radius: 24
            color: StarRayTheme.surfaceContainerHigh
            anchors.horizontalCenter: parent.horizontalCenter

            MaterialIcon {
                anchors.centerIn: parent
                name: root.iconName
                iconSize: 24
                color: StarRayTheme.primary
            }
        }

        Item { width: 1; height: 4 }

        Text {
            text: root.title
            font.family: StarRayTheme.fontSans
            font.pixelSize: 16
            font.weight: Font.DemiBold
            color: StarRayTheme.textOnSurface
            horizontalAlignment: Text.AlignHCenter
            width: parent.width
            wrapMode: Text.WordWrap
        }

        Text {
            text: root.subtitle
            font.family: StarRayTheme.fontSans
            font.pixelSize: 12
            color: StarRayTheme.textOnSurfaceVariant
            horizontalAlignment: Text.AlignHCenter
            width: parent.width
            wrapMode: Text.WordWrap
        }

        Item {
            visible: root.actionLabel.length > 0
            width: parent.width
            height: actionBtn.height + 8

            Rectangle {
                id: actionBtn
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                height: 40
                width: actionText.implicitWidth + 32
                radius: StarRayTheme.radiusDefault
                color: actionArea.containsMouse ? Qt.lighter(StarRayTheme.primaryContainer, 1.15) : StarRayTheme.primaryContainer
                border.width: 1
                border.color: Qt.rgba(6/255, 214/255, 240/255, 0.4)

                Text {
                    id: actionText
                    anchors.centerIn: parent
                    text: root.actionLabel
                    font.family: StarRayTheme.fontSans
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    color: StarRayTheme.textOnPrimaryContainer
                }

                MouseArea {
                    id: actionArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.actionClicked()
                }
            }
        }
    }
}
