import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Online payment of the vehicle registration fee or of selected fines
// (FR-09 / FR-42). The gateway is simulated by the PC, so the tester picks
// the gateway response here, exactly like the desktop payment dialog.
AppPage {
    id: page
    property string mode: "fee"      // "fee" or "fines"
    property var fineIds: []
    property string breakdown: ""
    property bool done: false
    title: qsTr("Payment")

    // Leaving a registration unpaid cancels the draft (same as Cancel on the PC).
    StackView.onRemoved: if (mode === "fee" && !done) api.post("/api/vehicles/cancel", {}, function() {})

    Card {
        SectionTitle { text: qsTr("Summary"); Layout.topMargin: 0 }
        Label {
            Layout.fillWidth: true
            text: page.breakdown
            font.family: "monospace"
            wrapMode: Text.Wrap
            color: Style.text
        }
    }

    Card {
        visible: !page.done
        Label { text: qsTr("Payment method"); color: Style.muted; font.pixelSize: 13 }
        ComboBox {
            id: method
            Layout.fillWidth: true
            model: page.app ? page.app.meta.paymentMethods : []
        }
        Label { text: qsTr("Payment gateway simulation (external system)"); color: Style.muted; font.pixelSize: 13; wrapMode: Text.Wrap; Layout.fillWidth: true }
        ComboBox {
            id: outcome
            Layout.fillWidth: true
            model: page.app ? page.app.meta.outcomes : []
        }
        Hint { text: qsTr("After a timeout the system first queries the original transaction before any new attempt, so you are never charged twice.") }
    }

    Banner { id: banner }

    Card {
        visible: receipt.text.length > 0
        SectionTitle { text: qsTr("Receipt"); Layout.topMargin: 0 }
        Label {
            id: receipt
            Layout.fillWidth: true
            font.family: "monospace"
            font.pixelSize: 12
            wrapMode: Text.Wrap
            color: Style.text
        }
    }

    Button {
        id: payButton
        Layout.fillWidth: true
        highlighted: true
        visible: !page.done
        text: qsTr("Pay now")
        onClicked: {
            banner.clear()
            payButton.enabled = false
            var path = page.mode === "fee" ? "/api/vehicles/pay" : "/api/fines/pay"
            var body = { method: method.currentText, outcome: outcome.currentIndex }
            if (page.mode === "fines") body.ids = page.fineIds
            api.post(path, body, function(ok, response) {
                payButton.enabled = true
                var message = String(response.message || "")
                var split = message.indexOf("\n\n")
                if (ok) {
                    page.done = true
                    banner.show(true, split >= 0 ? message.substring(0, split) : message)
                    receipt.text = split >= 0 ? message.substring(split + 2) : ""
                } else {
                    banner.show(false, message)
                    payButton.text = qsTr("Retry payment")
                }
            })
        }
    }
    Button {
        Layout.fillWidth: true
        flat: !page.done
        highlighted: page.done
        text: page.done ? qsTr("Done") : qsTr("Cancel")
        onClicked: page.navPop()
    }
}
