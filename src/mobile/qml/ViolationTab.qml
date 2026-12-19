import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

// Log a parking violation with photographic evidence (UC-06, FR-39, FR-40).
TabPage {
    id: tab
    property url photo: ""
    readonly property var meta: app ? app.meta : ({ violationTypes: [], locations: [] })
    function refresh() {}

    SectionTitle { text: qsTr("Log a parking violation") }
    Card {
        Label { text: qsTr("License plate"); color: Style.muted; font.pixelSize: 13 }
        RowLayout {
            Layout.fillWidth: true
            TextField {
                id: plate
                Layout.fillWidth: true
                placeholderText: qsTr("Enter the plate")
                inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText
                onTextEdited: lookupBanner.clear()
            }
            Button {
                text: qsTr("Look up")
                onClicked: api.get("/api/security/lookup", { plate: plate.text }, function(ok, response) {
                    lookupBanner.show(ok && response.registered, response.message)
                })
            }
        }
        Banner { id: lookupBanner }

        Label { text: qsTr("Category"); color: Style.muted; font.pixelSize: 13 }
        ComboBox {
            id: type
            Layout.fillWidth: true
            model: tab.meta.violationTypes.map(function(v) { return v.type + "  (" + qsTr("fine") + " " + v.fineText + ")" })
        }
        Label { text: qsTr("Location"); color: Style.muted; font.pixelSize: 13 }
        ComboBox {
            id: location
            Layout.fillWidth: true
            editable: true
            model: tab.meta.locations
        }
        TextArea {
            id: description
            inputMethodHints: Qt.ImhNoPredictiveText
            Layout.fillWidth: true
            Layout.preferredHeight: 90
            placeholderText: qsTr("Description")
            wrapMode: TextArea.Wrap
        }
        Label { text: qsTr("Photographic evidence"); color: Style.muted; font.pixelSize: 13 }
        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: tab.photo.toString().length > 0 ? api.fileName(tab.photo) : qsTr("No photo attached")
                elide: Label.ElideMiddle
                color: Style.text
            }
            Button { text: qsTr("Attach photo"); onClicked: photoDialog.open() }
        }
        Image {
            visible: tab.photo.toString().length > 0 && status === Image.Ready
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? Math.min(240, width * implicitHeight / Math.max(1, implicitWidth)) : 0
            fillMode: Image.PreserveAspectFit
            source: tab.photo
            asynchronous: true
        }
        Banner { id: banner }
        Button {
            id: submit
            Layout.fillWidth: true
            highlighted: true
            text: qsTr("Submit violation")
            onClicked: {
                banner.clear()
                if (tab.photo.toString().length === 0) { banner.show(false, qsTr("Attach photographic evidence.")); return }
                var data = api.readFileBase64(tab.photo)
                if (data.length === 0) { banner.show(false, qsTr("The photo could not be read or is larger than 8 MB.")); return }
                if (type.currentIndex < 0) return
                submit.enabled = false
                api.post("/api/security/violation", {
                             plate: plate.text, type: tab.meta.violationTypes[type.currentIndex].type,
                             description: description.text, location: location.editText,
                             fileName: api.fileName(tab.photo), fileBase64: data
                         }, function(ok, response) {
                             submit.enabled = true
                             banner.show(ok, response.message)
                             if (ok) {
                                 plate.text = ""; description.text = ""; tab.photo = ""; lookupBanner.clear()
                                 tab.home.refreshAll()
                             }
                         })
            }
        }
    }

    FileDialog {
        id: photoDialog
        title: qsTr("Photographic evidence")
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg *.bmp)")]
        onAccepted: tab.photo = selectedFile
    }
}
