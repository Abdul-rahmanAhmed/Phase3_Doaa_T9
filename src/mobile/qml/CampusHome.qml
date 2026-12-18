import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Home of a student / faculty / staff member: five bottom tabs.
Page {
    id: home
    readonly property var app: ApplicationWindow.window
    property var me: ({ name: "", category: "", universityId: "", rfid: "", unread: 0, permit: null,
                        unpaidFines: 0, outstandingText: "" })

    function navPush(url, properties) { return home.StackView.view.push(url, properties || {}) }
    function showTab(index) { tabBar.currentIndex = index }
    function reserveIn(zoneId) { reserveTab.selectZone(zoneId) }
    function loadMe() {
        api.get("/api/me", {}, function(ok, response) { if (ok) home.me = response })
    }
    function refreshAll() {
        app.loadMeta()
        loadMe()
        permitTab.refresh(); parkingTab.refresh(); reserveTab.refresh(); finesTab.refresh(); moreTab.refresh()
    }

    background: Rectangle { color: Style.background }

    // Coming back from another screen (payment, vehicles ...): show fresh data.
    StackView.onActivated: refreshAll()

    // Occupancy changes all the time; keep the numbers current while the app is open.
    Timer {
        interval: 30000
        repeat: true
        running: home.StackView.status === StackView.Active && Qt.application.state === Qt.ApplicationActive
        onTriggered: { home.loadMe(); if (tabBar.currentIndex === 1) parkingTab.refresh() }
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
                Label { text: "Erkenly"; font.pixelSize: 19; font.weight: Font.Bold }
                Label {
                    text: home.me.name.length > 0 ? home.me.name + " \u00b7 " + home.me.category : ""
                    font.pixelSize: 12; opacity: 0.85; elide: Label.ElideRight; Layout.fillWidth: true
                }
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
                }
            }
        }
    }

    StackLayout {
        anchors.fill: parent
        currentIndex: tabBar.currentIndex
        PermitTab { id: permitTab; home: home; onPulled: home.refreshAll() }
        ParkingTab { id: parkingTab; home: home; onPulled: home.refreshAll() }
        ReserveTab { id: reserveTab; home: home; onPulled: home.refreshAll() }
        FinesTab { id: finesTab; home: home; onPulled: home.refreshAll() }
        MoreTab { id: moreTab; home: home; onPulled: home.refreshAll() }
    }

    footer: TabBar {
        id: tabBar
        Material.accent: Style.blue
        font.capitalization: Font.MixedCase   // full words fit on narrow phones
        font.pixelSize: 13
        TabButton { text: qsTr("Permit") }
        TabButton { text: qsTr("Parking") }
        TabButton { text: qsTr("Reserve") }
        TabButton { text: home.me.unpaidFines > 0 ? qsTr("Fines (%1)").arg(home.me.unpaidFines) : qsTr("Fines") }
        TabButton { text: qsTr("More") }
    }
}
