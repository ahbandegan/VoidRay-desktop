import QtQuick
import QtQuick.Controls
import VoidRay

Column {
    id: root
    property string label: ""
    property string placeholderText: ""
    property alias text: input.text
    property bool multiline: false
    property int inputHeight: multiline ? 96 : 42

    signal accepted()

    function focusInput() {
        input.forceActiveFocus()
    }

    spacing: 4

    Text {
        visible: root.label.length > 0
        text: root.label
        font.family: StarRayTheme.fontSans
        font.pixelSize: 12
        font.weight: Font.Medium
        color: input.activeFocus ? StarRayTheme.primary : StarRayTheme.textOnSurfaceVariant
    }

    Rectangle {
        width: root.width
        height: root.inputHeight
        radius: StarRayTheme.radiusDefault
        color: StarRayTheme.surfaceContainer
        border.width: 1
        border.color: input.activeFocus ? StarRayTheme.primary : StarRayTheme.outlineVariant

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.IBeamCursor
            onClicked: input.forceActiveFocus()
            z: -1
        }

        Flickable {
            anchors.fill: parent
            anchors.margins: 10
            clip: true
            contentWidth: width
            contentHeight: input.contentHeight
            interactive: root.multiline

            TextEdit {
                id: input
                width: parent.width
                height: Math.max(parent.height, contentHeight)
                verticalAlignment: root.multiline ? TextEdit.AlignTop : TextEdit.AlignVCenter
                wrapMode: root.multiline ? TextEdit.Wrap : TextEdit.NoWrap
                color: StarRayTheme.textOnSurface
                selectionColor: StarRayTheme.primaryContainer
                selectedTextColor: StarRayTheme.textOnPrimaryContainer
                font.family: StarRayTheme.fontSans
                font.pixelSize: 14
                selectByMouse: true

                Keys.onReturnPressed: function(event) {
                    if (!root.multiline) {
                        event.accepted = true
                        root.accepted()
                    } else {
                        event.accepted = false
                    }
                }
                Keys.onEnterPressed: function(event) {
                    if (!root.multiline) {
                        event.accepted = true
                        root.accepted()
                    } else {
                        event.accepted = false
                    }
                }

                Text {
                    anchors.fill: parent
                    verticalAlignment: root.multiline ? TextEdit.AlignTop : TextEdit.AlignVCenter
                    text: root.placeholderText
                    color: StarRayTheme.textOnSurfaceVariant
                    font: input.font
                    visible: input.text.length === 0
                    elide: Text.ElideRight
                }
            }
        }
    }
}
