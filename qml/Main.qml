import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VoidRay

ApplicationWindow {
    id: window
    visible: true
    width: 460
    height: 820
    minimumWidth: 400
    minimumHeight: 660
    title: "VoidRay"
    color: StarRayTheme.background

    property int currentTab: 0 // 0=Home, 1=Profiles, 2=Settings
    property bool showingStatistics: false
    property bool startupPromptShown: false

    Component.onCompleted: {
        if (!voidRay.activeCoreInstalled && !startupPromptShown) {
            startupPromptShown = true
            Qt.callLater(function() {
                coreInstallDialog.openFor("", "startup")
            })
        }
    }

    onClosing: function(close) {
        if (voidRay.closeToTray) {
            close.accepted = false
            window.hide()
        } else {
            voidRay.disconnectVpn()
            Qt.quit()
        }
    }

    Connections {
        target: voidRay
        function onToastMessage(msg) {
            toastBanner.show(msg)
        }
        function onNavigateToProfilesRequested() {
            window.showingStatistics = false
            window.currentTab = 1
        }
        function onNavigateToSettingsRequested() {
            window.showingStatistics = false
            window.currentTab = 2
        }
        function onCoreInstallPromptRequested(engineKey, reason) {
            coreInstallDialog.openFor(engineKey, reason)
        }
        function onTunPermissionPromptRequested(passwordMode, reason, autoConnectAfter) {
            tunPermissionDialog.openPrompt(passwordMode, reason, autoConnectAfter)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Main Screen Host
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            HomeScreen {
                anchors.fill: parent
                visible: !window.showingStatistics && window.currentTab === 0
                onNavigateToProfiles: window.currentTab = 1
                onNavigateToStatistics: window.showingStatistics = true
                onRequestCoreInstall: function(target) { coreInstallDialog.openFor(target, "manual") }
            }

            ProfilesScreen {
                anchors.fill: parent
                visible: !window.showingStatistics && window.currentTab === 1
            }

            SettingsScreen {
                anchors.fill: parent
                visible: !window.showingStatistics && window.currentTab === 2
                onRequestCoreInstall: function(target) { coreInstallDialog.openFor(target, "manual") }
            }

            StatisticsScreen {
                anchors.fill: parent
                visible: window.showingStatistics
                onNavigateBack: window.showingStatistics = false
            }

            ToastBanner {
                id: toastBanner
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 16
                z: 200
            }
        }

        // Persistent Bottom Navigation Bar (hidden on Statistics screen, matching Android)
        VoidRayBottomBar {
            Layout.fillWidth: true
            visible: !window.showingStatistics
            currentTab: window.currentTab
            onSelectTab: function(idx) {
                window.showingStatistics = false
                window.currentTab = idx
            }
        }
    }

    CoreInstallDialog {
        id: coreInstallDialog
    }

    TunPermissionDialog {
        id: tunPermissionDialog
    }
}
