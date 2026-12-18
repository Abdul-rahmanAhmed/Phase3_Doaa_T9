import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Home of a security officer: verify permits, log violations, record
// visitors at the gate and handle security alerts.
Page {
    id: home
    readonly property var app: ApplicationWindow.window
    property var me: ({ name: "", unread: 0 })
    property int openAlerts: 0

    function navPush(url, properties) { return home.StackView.view.push(url, properties || {}) }
    function showTab(index) { tabBar.currentIndex = index }
    function loadMe() {
        api.get("/api/me", {}, function(ok, response) { if (ok) home.me = response })
    }
    function refreshAll() {
        app.loadMeta()
        loadMe()
        violationTab.refresh(); visitorTab.refresh(); alertsTab.refresh()
    }

    background: Rectangle { color: Style.background }
    StackView.onActivated: refreshAll()

    Timer {
        interval: 30000
        repeat: true
        running: home.StackView.status === StackView.Active && Qt.application.state === Qt.ApplicationActive
        onTriggered: alertsTab.refresh()
    }

    header: ToolBar {
        Material.background: Style.navy
        Material.foreground: "white"
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            ColumnLayout {
                spacing: 0
                Layout.fillWidth: true
                Label { text: qsTr("Erkenly Security"); font.pixelSize: 19; font.weight: Font.Bold }
                Label { text: home.me.name; font.pixelSize: 12; opacity: 0.85; elide: Label.ElideRight; Layout.fillWidth: true }
            }
            ToolButton {
                text: home.me.unread > 0 ? qsTr("Inbox (%1)").arg(home.me.unread) : qsTr("Inbox")
                font.pixelSize: 13
                onClicked: home.navPush(Qt.resolvedUrl("NotificationsPage.qml"))
            }
            ToolButton {
                text: "\u22ee"
                font.pixelSize: 22
                onClicked: menu.open()
                Menu {
                    id: menu
                    y: parent.height
                    MenuItem { text: qsTr("Refresh"); onTriggered: home.refreshAll() }
                    MenuItem { text: qsTr("Log out"); onTriggered: home.app.logout() }
                    MenuItem { text: qsTr("Disconnect from this PC"); onTriggered: { api.forget(); home.app.showConnect() } }
                }
            }
        }
    }

    StackLayout {
        anchors.fill: parent
        currentIndex: tabBar.currentIndex
        VerifyTab { id: verifyTab; home: home }
        ViolationTab { id: violationTab; home: home; onPulled: home.refreshAll() }
        GateVisitorTab { id: visitorTab; home: home }
        AlertsTab { id: alertsTab; home: home; onPulled: home.refreshAll() }
    }

    footer: TabBar {
        id: tabBar
        Material.accent: Style.blue
        font.capitalization: Font.MixedCase   // full words fit on narrow phones
        font.pixelSize: 13
        TabButton { text: qsTr("Verify") }
        TabButton { text: qsTr("Violation") }
        TabButton { text: qsTr("Visitor") }
        TabButton { text: home.openAlerts > 0 ? qsTr("Alerts (%1)").arg(home.openAlerts) : qsTr("Alerts") }
    }
}
