import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Record a visitor who arrives at the gate without a pass (FR-31).
TabPage {
    id: tab
    readonly property real pcNow: app && app.meta ? app.meta.now : Date.now() / 1000
    property bool timeSet: false
    function refresh() {}

    Component.onCompleted: { from.setFromNow(0); to.setFromNow(2) }
    onPcNowChanged: if (!timeSet) { timeSet = true; from.setFromNow(0); to.setFromNow(2) }

    SectionTitle { text: qsTr("Record a visitor at the gate") }
    Card {
        Hint { text: qsTr("The request is sent to the parking administration, which issues the temporary QR pass to the visitor's phone.") }
        VisitorFields { id: details; purposeOptional: false }
        DateTimeField { id: from; label: qsTr("From"); now: tab.pcNow; maxDays: 7; allowNow: true }
        DateTimeField { id: to; label: qsTr("To"); now: tab.pcNow; maxDays: 7 }
        Banner { id: banner }
        Button {
            Layout.fillWidth: true
            highlighted: true
            text: qsTr("Record visitor request")
            onClicked: {
                banner.clear()
                var body = details.values()
                body.from = from.epoch()
                body.to = to.epoch()
                api.post("/api/security/visitor", body, function(ok, response) {
                    banner.show(ok, response.message)
                    if (ok) { details.clear(); from.startingNow = true }
                })
            }
        }
    }
}
