import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// My vehicles and registration requests (FR-08..11).
AppPage {
    id: page
    property var vehicles: []
    property var requests: []
    property string limitText: ""
    title: qsTr("My vehicles")

    function refresh() {
        api.get("/api/vehicles", {}, function(ok, response) {
            if (!ok) { banner.show(false, response.message); return }
            page.vehicles = response.vehicles
            page.requests = response.requests
            page.limitText = qsTr("You may register up to %1 vehicle(s); you currently have %2. Fee: %3 per registration.")
                             .arg(response.maxVehicles).arg(response.count).arg(response.feeText)
        })
    }
    StackView.onActivated: refresh()

    Banner { id: banner }
    Hint { text: page.limitText }
    Button {
        Layout.fillWidth: true
        highlighted: true
        text: qsTr("Register a new vehicle")
        onClicked: page.navPush(Qt.resolvedUrl("RegisterVehiclePage.qml"))
    }

    SectionTitle { text: qsTr("Vehicles") }
    Hint { visible: page.vehicles.length === 0; text: qsTr("No vehicles registered yet.") }
    Repeater {
        model: page.vehicles
        Card {
            spacing: 4
            RowLayout {
                Layout.fillWidth: true
                Label { text: modelData.plate; font.pixelSize: 17; font.weight: Font.Bold; color: Style.text; Layout.fillWidth: true }
                StatusChip { status: modelData.status }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Style.muted
                text: qsTr("%1 %2, %3\nVehicle %4 \u00b7 permit %5").arg(modelData.make).arg(modelData.model)
                      .arg(modelData.color).arg(modelData.id).arg(modelData.permit)
            }
            Button {
                flat: true
                text: qsTr("Edit model / colour")
                onClicked: {
                    editDialog.vehicleId = modelData.id
                    editModel.text = modelData.model
                    editColor.text = modelData.color
                    editDialog.open()
                }
            }
        }
    }

    SectionTitle { text: qsTr("Registration requests") }
    Hint { visible: page.requests.length === 0; text: qsTr("No registration requests yet.") }
    Repeater {
        model: page.requests
        Card {
            spacing: 4
            RowLayout {
                Layout.fillWidth: true
                Label { text: modelData.plate; font.weight: Font.Bold; color: Style.text; Layout.fillWidth: true }
                StatusChip { status: modelData.status }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Style.muted
                text: qsTr("Request %1 \u00b7 fee %2 \u00b7 receipt %3").arg(modelData.id).arg(modelData.feeText).arg(modelData.receipt)
                      + (modelData.note.length > 0 ? "\n" + qsTr("Note: %1").arg(modelData.note) : "")
            }
        }
    }

    Dialog {
        id: editDialog
        property string vehicleId: ""
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent.width - 32, 420)
        modal: true
        title: qsTr("Edit vehicle")
        standardButtons: Dialog.Save | Dialog.Cancel
        ColumnLayout {
            anchors.fill: parent
            TextField { id: editModel; Layout.fillWidth: true; placeholderText: qsTr("Model"); inputMethodHints: Qt.ImhNoPredictiveText }
            TextField { id: editColor; Layout.fillWidth: true; placeholderText: qsTr("Colour"); inputMethodHints: Qt.ImhNoPredictiveText }
        }
        onAccepted: api.post("/api/vehicles/update", { vehicleId: vehicleId, model: editModel.text, color: editColor.text },
                             function(ok, response) { banner.show(ok, response.message); page.refresh() })
    }
}
