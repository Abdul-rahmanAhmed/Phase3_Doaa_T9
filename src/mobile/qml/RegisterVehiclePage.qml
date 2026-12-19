import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

// Register a vehicle: details + copy of the registration license, then pay (FR-08, FR-09).
AppPage {
    id: page
    property url document: ""
    title: qsTr("Register vehicle")

    Card {
        Hint { text: qsTr("Enter the vehicle details exactly as on the registration license and attach a copy of it.") }
        TextField { id: plate; Layout.fillWidth: true; placeholderText: qsTr("License plate (e.g. ABC 1234)"); inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText }
        TextField { id: make; Layout.fillWidth: true; placeholderText: qsTr("Make (e.g. Toyota)"); inputMethodHints: Qt.ImhNoPredictiveText }
        TextField { id: model; Layout.fillWidth: true; placeholderText: qsTr("Model (e.g. Corolla)"); inputMethodHints: Qt.ImhNoPredictiveText }
        TextField { id: color; Layout.fillWidth: true; placeholderText: qsTr("Colour"); inputMethodHints: Qt.ImhNoPredictiveText }
        Label { text: qsTr("Registration license (PDF, JPG or PNG)"); color: Style.muted; font.pixelSize: 13 }
        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: page.document.toString().length > 0 ? api.fileName(page.document) : qsTr("No file chosen")
                elide: Label.ElideMiddle
                color: Style.text
            }
            Button { text: qsTr("Choose file"); onClicked: fileDialog.open() }
        }
        Banner { id: banner }
        Button {
            id: next
            Layout.fillWidth: true
            highlighted: true
            text: qsTr("Continue to payment")
            onClicked: {
                banner.clear()
                if (page.document.toString().length === 0) {
                    banner.show(false, qsTr("Attach a copy of the vehicle registration license (PDF, JPG or PNG)."))
                    return
                }
                var data = api.readFileBase64(page.document)
                if (data.length === 0) {
                    banner.show(false, qsTr("The file could not be read or is larger than 8 MB."))
                    return
                }
                next.enabled = false
                api.post("/api/vehicles/start", { plate: plate.text, make: make.text, model: model.text, color: color.text,
                                                  fileName: api.fileName(page.document), fileBase64: data },
                         function(ok, response) {
                             next.enabled = true
                             if (!ok) { banner.show(false, response.message); return }
                             page.navReplace(Qt.resolvedUrl("PaymentPage.qml"),
                                             { mode: "fee", breakdown: response.breakdown, title: qsTr("Pay registration fee") })
                         })
            }
        }
    }

    FileDialog {
        id: fileDialog
        title: qsTr("Choose the registration license")
        nameFilters: [qsTr("Documents and photos (*.pdf *.jpg *.jpeg *.png)")]
        onAccepted: page.document = selectedFile
    }
}
