import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AppPage {
    title: qsTr("Create account")

    Card {
        Hint { text: qsTr("Your ID and e-mail are checked against the university directory. A verification code is "
                          + "e-mailed to you (on the demo PC: Simulator > SMS / e-mail outbox).") }
        ComboBox {
            id: role
            Layout.fillWidth: true
            textRole: "label"
            valueRole: "value"
            model: [{ label: qsTr("Student"), value: "Student" },
                    { label: qsTr("Faculty (Professor / Teaching Assistant)"), value: "Faculty" },
                    { label: qsTr("Staff"), value: "Staff" }]
        }
        TextField { id: universityId; Layout.fillWidth: true; placeholderText: qsTr("University ID"); inputMethodHints: Qt.ImhNoPredictiveText }
        TextField {
            id: email
            Layout.fillWidth: true
            placeholderText: qsTr("University e-mail")
            inputMethodHints: Qt.ImhEmailCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
        }
        TextField { id: phone; Layout.fillWidth: true; placeholderText: qsTr("Mobile phone (optional)"); inputMethodHints: Qt.ImhDialableCharactersOnly | Qt.ImhNoPredictiveText }
        TextField { id: password; Layout.fillWidth: true; placeholderText: qsTr("Password (8+ characters, a letter and a digit)"); echoMode: TextInput.Password; inputMethodHints: Qt.ImhNoPredictiveText }
        TextField { id: confirm; Layout.fillWidth: true; placeholderText: qsTr("Confirm password"); echoMode: TextInput.Password; inputMethodHints: Qt.ImhNoPredictiveText }
        Banner { id: banner }
        Button {
            Layout.fillWidth: true
            text: qsTr("Create account")
            highlighted: true
            onClicked: {
                banner.clear()
                api.post("/api/register", { universityId: universityId.text, email: email.text, phone: phone.text,
                                            password: password.text, confirm: confirm.text, role: role.currentValue },
                         function(ok, response) {
                             if (!ok) { banner.show(false, response.message); return }
                             app.toast(response.message)
                             navReplace(Qt.resolvedUrl("VerifyPage.qml"), { email: email.text })
                         })
            }
        }
    }
}
