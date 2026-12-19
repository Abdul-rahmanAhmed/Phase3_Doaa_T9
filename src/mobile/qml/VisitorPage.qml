import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Visitors (no account): request a temporary pass (FR-31) or show an issued one (FR-35).
AppPage {
    id: page
    property var passes: []
    property bool searched: false
    readonly property real pcNow: app && app.meta ? app.meta.now : Date.now() / 1000
    title: qsTr("Visitors")

    Component.onCompleted: {
        // Visitors are not logged in, but the phone is paired, so the PC time is available.
        api.get("/api/meta", {}, function(ok, response) {
            if (ok) page.app.meta = response
            from.setFromNow(0)
            to.setFromNow(3)
        })
        from.setFromNow(0)
        to.setFromNow(3)
    }

    SectionTitle { text: qsTr("Request a temporary visitor parking pass") }
    Card {
        VisitorFields { id: details }
        DateTimeField { id: from; label: qsTr("Visit from"); now: page.pcNow; maxDays: 14 }
        DateTimeField { id: to; label: qsTr("Visit until"); now: page.pcNow; maxDays: 14 }
        Banner { id: requestBanner }
        Button {
            Layout.fillWidth: true
            highlighted: true
            text: qsTr("Submit request")
            onClicked: {
                requestBanner.clear()
                var body = details.values()
                body.from = from.epoch()
                body.to = to.epoch()
                api.post("/api/visitor/request", body, function(ok, response) {
                    requestBanner.show(ok, response.message)
                    if (ok) { lookupId.text = body.visitorId; lookupPhone.text = body.phone }
                })
            }
        }
        Hint { text: qsTr("The parking administration reviews the request and sends your QR pass by SMS.") }
    }

    SectionTitle { text: qsTr("Already issued? Show my QR pass") }
    Card {
        TextField { id: lookupId; Layout.fillWidth: true; placeholderText: qsTr("ID number"); inputMethodHints: Qt.ImhNoPredictiveText }
        TextField { id: lookupPhone; Layout.fillWidth: true; placeholderText: qsTr("Mobile phone"); inputMethodHints: Qt.ImhDialableCharactersOnly | Qt.ImhNoPredictiveText }
        Button {
            Layout.fillWidth: true
            text: qsTr("Show my pass")
            onClicked: api.post("/api/visitor/passes", { visitorId: lookupId.text, phone: lookupPhone.text }, function(ok, response) {
                page.searched = true
                page.passes = ok ? response.passes : []
                if (!ok) lookupBanner.show(false, response.message)
                else if (response.passes.length === 0) lookupBanner.show(false, qsTr("No visitor requests match this ID number and phone."))
                else lookupBanner.clear()
            })
        }
        Banner { id: lookupBanner }
    }

    Repeater {
        model: page.passes
        Card {
            spacing: 4
            RowLayout {
                Layout.fillWidth: true
                Label { text: qsTr("Pass %1").arg(modelData.id); font.weight: Font.Bold; color: Style.text; Layout.fillWidth: true }
                StatusChip { status: modelData.status }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Style.muted
                text: qsTr("Zone: %1 \u00b7 plate %2\n%3  ->  %4").arg(modelData.zone).arg(modelData.plate)
                      .arg(modelData.fromText).arg(modelData.toText)
            }
            Hint { visible: modelData.status === "Pending"; text: qsTr("Waiting for the parking administration.") }
            Button {
                visible: modelData.status === "Active"
                Layout.fillWidth: true
                highlighted: true
                text: qsTr("Show QR pass")
                onClicked: page.navPush(Qt.resolvedUrl("QrPage.qml"), {
                    title: qsTr("Visitor parking pass"),
                    qr: modelData.qr,
                    details: qsTr("Pass %1\nZone: %2\nValid: %3  ->  %4\nPlate: %5").arg(modelData.id).arg(modelData.zone)
                             .arg(modelData.fromText).arg(modelData.toText).arg(modelData.plate)
                })
            }
        }
    }
}
