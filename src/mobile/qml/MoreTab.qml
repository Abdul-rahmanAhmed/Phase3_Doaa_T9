import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Vehicles, notifications, connection and log out.
TabPage {
    id: tab
    function refresh() {}

    Card {
        spacing: 2
        SectionTitle { text: qsTr("Vehicles"); Layout.topMargin: 0 }
        Button { flat: true; text: qsTr("My vehicles and registration requests"); onClicked: tab.home.navPush(Qt.resolvedUrl("VehiclesPage.qml")) }
        Button { flat: true; text: qsTr("Register a new vehicle"); onClicked: tab.home.navPush(Qt.resolvedUrl("RegisterVehiclePage.qml")) }
    }
    Card {
        spacing: 2
        SectionTitle { text: qsTr("Messages"); Layout.topMargin: 0 }
        Button {
            flat: true
            text: tab.home && tab.home.me.unread > 0 ? qsTr("Notifications (%1 new)").arg(tab.home.me.unread) : qsTr("Notifications")
            onClicked: tab.home.navPush(Qt.resolvedUrl("NotificationsPage.qml"))
        }
    }
    Card {
        spacing: 2
        SectionTitle { text: qsTr("Connection"); Layout.topMargin: 0 }
        Hint { text: qsTr("Connected to the Erkenly desktop app at %1 over Wi-Fi. All data lives on that PC.").arg(api.serverUrl) }
        Button { flat: true; text: qsTr("Log out"); onClicked: tab.app.logout() }
        Button { flat: true; text: qsTr("Disconnect from this PC"); onClicked: { api.forget(); tab.app.showConnect() } }
    }
}
