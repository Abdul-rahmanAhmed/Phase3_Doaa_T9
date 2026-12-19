import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Visitor details shared by the visitor's own request and the gate registration.
ColumnLayout {
    id: fields
    property bool purposeOptional: true
    Layout.fillWidth: true
    spacing: 10

    function values() {
        return { visitorId: visitorId.text, name: name.text, phone: phone.text, plate: plate.text,
                 host: host.text, purpose: purpose.text }
    }
    function clear() {
        visitorId.text = ""; name.text = ""; phone.text = ""; plate.text = ""; host.text = ""; purpose.text = ""
    }

    TextField { id: visitorId; Layout.fillWidth: true; placeholderText: qsTr("ID number (national ID or passport)"); inputMethodHints: Qt.ImhNoPredictiveText }
    TextField { id: name; Layout.fillWidth: true; placeholderText: qsTr("Full name"); inputMethodHints: Qt.ImhNoPredictiveText }
    TextField { id: phone; Layout.fillWidth: true; placeholderText: qsTr("Mobile phone"); inputMethodHints: Qt.ImhDialableCharactersOnly | Qt.ImhNoPredictiveText }
    TextField { id: plate; Layout.fillWidth: true; placeholderText: qsTr("Vehicle plate"); inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText }
    TextField { id: host; Layout.fillWidth: true; placeholderText: qsTr("Host department (e.g. Faculty of Computers & AI)"); inputMethodHints: Qt.ImhNoPredictiveText }
    TextField { id: purpose; Layout.fillWidth: true; placeholderText: fields.purposeOptional ? qsTr("Purpose (optional)") : qsTr("Purpose"); inputMethodHints: Qt.ImhNoPredictiveText }
}
