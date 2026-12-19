import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AppPage {
    property alias email: emailField.text
    title: qsTr("Reset password")

    Card {
        TextField { id: emailField; Layout.fillWidth: true; placeholderText: qsTr("University e-mail"); inputMethodHints: Qt.ImhEmailCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText }
        Button {
            Layout.fillWidth: true
            flat: true
            text: qsTr("E-mail me a reset code")
            onClicked: api.post("/api/reset/request", { email: emailField.text }, function(ok, response) { banner.show(ok, response.message) })
        }
        TextField { id: code; Layout.fillWidth: true; placeholderText: qsTr("Reset code"); inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText; maximumLength: 6 }
        TextField { id: password; Layout.fillWidth: true; placeholderText: qsTr("New password"); echoMode: TextInput.Password; inputMethodHints: Qt.ImhNoPredictiveText }
        TextField { id: confirm; Layout.fillWidth: true; placeholderText: qsTr("Confirm new password"); echoMode: TextInput.Password; inputMethodHints: Qt.ImhNoPredictiveText }
        Banner { id: banner }
        Button {
            Layout.fillWidth: true
            text: qsTr("Set new password")
            highlighted: true
            onClicked: api.post("/api/reset/confirm", { email: emailField.text, code: code.text, password: password.text,
                                                        confirm: confirm.text }, function(ok, response) {
                if (!ok) { banner.show(false, response.message); return }
                app.toast(response.message)
                navPop()
            })
        }
    }
}
