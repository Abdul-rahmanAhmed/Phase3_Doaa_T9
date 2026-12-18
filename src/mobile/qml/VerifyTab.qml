import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Verify a permit with the handheld verifier (FR-37, FR-38).
TabPage {
    id: tab
    property string details: ""

    SectionTitle { text: qsTr("Verify a parking permit") }
    Card {
        Hint { text: qsTr("Enter the RFID card number, or the text of the permit / visitor QR code read by the handheld scanner. Both methods identify the same permit.") }
        RowLayout {
            Layout.fillWidth: true
            RadioButton { id: rfid; text: qsTr("RFID card"); checked: true }
            RadioButton { id: qr; text: qsTr("QR code") }
        }
        TextField {
            id: credential
            Layout.fillWidth: true
            placeholderText: rfid.checked ? qsTr("RFID card number (e.g. RFID-1001)") : qsTr("QR code text")
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            onAccepted: scan.clicked()
        }
        Banner { id: banner }
        Button {
            id: scan
            Layout.fillWidth: true
            highlighted: true
            text: qsTr("Scan / verify")
            onClicked: {
                banner.clear()
                tab.details = ""
                api.post("/api/security/scan", { credential: credential.text, method: rfid.checked ? "RFID" : "QR" },
                         function(ok, response) {
                             banner.show(ok, response.message)
                             tab.details = response.details || ""
                             tab.home.refreshAll()   // failed attempts may raise an alert
                         })
            }
        }
    }
    Card {
        visible: tab.details.length > 0
        SectionTitle { text: qsTr("Permit details"); Layout.topMargin: 0 }
        Label {
            Layout.fillWidth: true
            text: tab.details
            font.family: "monospace"
            font.pixelSize: 12
            wrapMode: Text.Wrap
            color: Style.text
        }
    }
}
