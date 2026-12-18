import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// In-app notifications (permit decisions, fines, reservation reminders ...).
AppPage {
    id: page
    property var notifications: []
    title: qsTr("Notifications")

    function refresh() {
        api.get("/api/notifications", {}, function(ok, response) {
            if (ok) page.notifications = response.notifications
            else banner.show(false, response.message)
        })
    }
    Component.onCompleted: refresh()

    toolButtons: ToolButton {
        text: qsTr("Mark all read")
        font.pixelSize: 13
        onClicked: api.post("/api/notifications/read", {}, function() { page.refresh() })
    }

    Banner { id: banner }
    Hint { visible: page.notifications.length === 0; text: qsTr("No notifications yet.") }
    Repeater {
        model: page.notifications
        Card {
            spacing: 4
            border.color: modelData.read ? Style.border : Style.blue
            RowLayout {
                Layout.fillWidth: true
                Label { text: modelData.sentText + " \u00b7 " + modelData.channel; color: Style.muted; font.pixelSize: 12; Layout.fillWidth: true }
                StatusChip { visible: !modelData.read; status: "New" }
            }
            Label { text: modelData.message; wrapMode: Text.Wrap; color: Style.text; Layout.fillWidth: true }
        }
    }
}
