import QtQuick
import QtQuick.Window

Item {
    id: root
    property string name: ""
    property color color: "#F8FAFC"
    property int iconSize: 20

    width: iconSize
    height: iconSize

    Image {
        anchors.fill: parent
        visible: root.name.length > 0
        source: root.name.length > 0
            ? ("image://voidray-icon/" + encodeURIComponent(root.name) + "/" + encodeURIComponent(String(root.color)))
            : ""
        sourceSize: Qt.size(
            Math.max(24, Math.ceil(root.width * Math.max(1.0, Screen.devicePixelRatio || 1.0))),
            Math.max(24, Math.ceil(root.height * Math.max(1.0, Screen.devicePixelRatio || 1.0)))
        )
        fillMode: Image.PreserveAspectFit
        smooth: true
        mipmap: true
        cache: true
        asynchronous: false
    }
}
