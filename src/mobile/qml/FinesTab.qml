import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Fines & violations: evidence (FR-41) and online payment (FR-42).
TabPage {
    id: tab
    property var fines: []
    property string outstanding: ""
    property var selected: []       // fine IDs ticked for payment
    property string shownEvidence: ""
    readonly property var unpaid: fines.filter(function(f) { return !f.paid })

    function refresh() {
        api.get("/api/fines", {}, function(ok, response) {
            if (!ok) { banner.show(false, response.message); return }
            tab.fines = response.fines
            tab.outstanding = response.outstandingText
            // keep only selections that are still unpaid
            tab.selected = tab.selected.filter(function(id) {
                return response.fines.some(function(f) { return f.id === id && !f.paid })
            })
            if (tab.unpaid.length === 0) banner.show(true, qsTr("No unpaid fines on your account."))
            else banner.show(false, qsTr("%1 unpaid fine(s), %2 outstanding. Overdue fines suspend your permit and "
                                         + "reservations until paid.").arg(tab.unpaid.length).arg(tab.outstanding))
        })
    }
    function toggle(id, on) {
        var list = selected.filter(function(x) { return x !== id })
        if (on) list.push(id)
        selected = list
    }
    function amountOf(fine) { return parseFloat(String(fine.amountText).replace(/[^0-9.]/g, "")) || 0 }
    function currencyOf(fine) { var m = String(fine.amountText).match(/[A-Za-z]+/); return m ? m[0] : "" }
    function pay() {
        var chosen = fines.filter(function(f) { return selected.indexOf(f.id) >= 0 })
        if (chosen.length === 0) return
        var total = 0
        var text = qsTr("Parking fine payment") + "\n"
        for (var i = 0; i < chosen.length; ++i) {
            text += "  " + chosen[i].id + " : " + chosen[i].amountText + "\n"
            total += amountOf(chosen[i])
        }
        text += "  " + qsTr("Total") + " : " + total.toFixed(2) + " " + currencyOf(chosen[0])
        home.navPush(Qt.resolvedUrl("PaymentPage.qml"), { mode: "fines", fineIds: selected.slice(), breakdown: text,
                                                          title: qsTr("Pay parking fines") })
    }

    Banner { id: banner }

    Button {
        Layout.fillWidth: true
        highlighted: true
        visible: tab.unpaid.length > 0
        enabled: tab.selected.length > 0
        text: tab.selected.length > 0 ? qsTr("Pay %1 selected fine(s)").arg(tab.selected.length)
                                      : qsTr("Tick the fines you want to pay")
        onClicked: tab.pay()
    }

    Repeater {
        model: tab.fines
        Card {
            spacing: 6
            RowLayout {
                Layout.fillWidth: true
                CheckBox {
                    visible: !modelData.paid
                    checked: tab.selected.indexOf(modelData.id) >= 0
                    onToggled: tab.toggle(modelData.id, checked)
                    Layout.leftMargin: -8
                }
                ColumnLayout {
                    spacing: 0
                    Layout.fillWidth: true
                    Label { text: modelData.type; font.weight: Font.Bold; color: Style.text; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    Label { text: modelData.amountText; color: Style.text; font.pixelSize: 15 }
                }
                StatusChip { status: modelData.overdue && !modelData.paid ? "Overdue" : modelData.status }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Style.muted
                text: qsTr("Fine %1 \u00b7 plate %2\n%3 \u00b7 %4\nDue %5").arg(modelData.id).arg(modelData.plate)
                      .arg(modelData.location).arg(modelData.recordedText).arg(modelData.dueText)
                      + (modelData.description.length > 0 ? "\n" + modelData.description : "")
            }
            Button {
                flat: true
                visible: modelData.hasEvidence
                text: tab.shownEvidence === modelData.id ? qsTr("Hide evidence photo") : qsTr("Show evidence photo")
                onClicked: tab.shownEvidence = (tab.shownEvidence === modelData.id ? "" : modelData.id)
            }
            Image {
                visible: tab.shownEvidence === modelData.id
                Layout.fillWidth: true
                Layout.preferredHeight: visible ? (status === Image.Ready ? width * implicitHeight / Math.max(1, implicitWidth) : 60) : 0
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                cache: false
                source: visible ? api.evidenceUrl(modelData.id) : ""
                Label {
                    anchors.centerIn: parent
                    visible: parent.status !== Image.Ready
                    color: Style.muted
                    text: parent.status === Image.Error ? qsTr("The evidence photo is not available.") : qsTr("Loading photo...")
                }
            }
        }
    }
}
