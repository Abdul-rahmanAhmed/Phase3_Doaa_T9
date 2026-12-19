import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AppPage {
    property alias email: emailField.text
    title: qsTr("Verify account")

    Card {
        Hint { text: qsTr("Enter the 6-digit code that was e-mailed to you.") }
        TextField { id: emailField; Layout.fillWidth: true; placeholderText: qsTr("University e-mail"); inputMethodHints: Qt.ImhEmailCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText }
        TextField { id: code; Layout.fillWidth: true; placeholderText: qsTr("Verification code"); inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText; maximumLength: 6 }
        Banner { id: banner }
        Button {
            Layout.fillWidth: true
            text: qsTr("Verify")
            highlighted: true
            onClicked: api.post("/api/verify", { email: emailField.text, code: code.text }, function(ok, response) {
                if (!ok) { banner.show(false, response.message); return }
                app.toast(response.message)
                navPop()
            })
        }
        Button {
            Layout.fillWidth: true
            flat: true
            text: qsTr("Send a new code")
            onClicked: api.post("/api/resend", { email: emailField.text }, function(ok, response) { banner.show(ok, response.message) })
        }
    }
}
