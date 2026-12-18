import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Security alerts raised for this officer (FR-43, FR-44).
TabPage {
    id: tab
    property var alerts: []

    function refresh() {
        api.get("/api/security/alerts", {}, function(ok, response) {
            if (!ok) { banner.show(false, response.message); return }
            banner.clear()
            tab.alerts = response.alerts
            tab.home.openAlerts = response.alerts.filter(function(a) { return a.status !== "Acknowledged" }).length
        })
    }

    SectionTitle { text: qsTr("Security alerts") }
    Hint { text: qsTr("Raised for repeated failed verifications, expired or revoked permits, safety hazards, blacklisted or repeat offenders and unregistered vehicles.") }
    Banner { id: banner }
    Hint { visible: tab.alerts.length === 0; text: qsTr("No alerts.") }
    Repeater {
        model: tab.alerts
        Card {
            spacing: 4
            border.color: modelData.status === "Acknowledged" ? Style.border : Style.bad
            RowLayout {
                Layout.fillWidth: true
                Label { text: modelData.type; font.weight: Font.Bold; color: Style.text; wrapMode: Text.Wrap; Layout.fillWidth: true }
                StatusChip { status: modelData.status }
            }
            Label { text: modelData.raisedText + " \u00b7 " + modelData.id; color: Style.muted; font.pixelSize: 12 }
            Label { text: modelData.description; wrapMode: Text.Wrap; color: Style.text; Layout.fillWidth: true }
            Button {
                visible: modelData.status !== "Acknowledged"
                flat: true
                text: qsTr("Acknowledge")
                onClicked: api.post("/api/security/alerts/ack", { id: modelData.id }, function(ok, response) {
                    tab.app.toast(response.message || "")
                    tab.refresh()
                })
            }
        }
    }
}
