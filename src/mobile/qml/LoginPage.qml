import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AppPage {
    title: "Erkenly"

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: brand.implicitHeight + 36
        radius: 14
        gradient: Gradient {
            GradientStop { position: 0; color: Style.navy }
            GradientStop { position: 1; color: Style.blue }
        }
        ColumnLayout {
            id: brand
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 18 }
            Label { text: "Erkenly"; color: "white"; font.pixelSize: 30; font.weight: Font.Black }
            Label {
                text: qsTr("Smart Campus Parking & Permit Management")
                color: "white"; font.pixelSize: 14; wrapMode: Text.Wrap; Layout.fillWidth: true
            }
        }
    }

    Card {
        SectionTitle { text: qsTr("Log in") }
        TextField {
            id: email
            Layout.fillWidth: true
            placeholderText: qsTr("University e-mail")
            inputMethodHints: Qt.ImhEmailCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
        }
        TextField {
            id: password
            inputMethodHints: Qt.ImhNoPredictiveText
            Layout.fillWidth: true
            placeholderText: qsTr("Password")
            echoMode: TextInput.Password
            onAccepted: loginButton.clicked()
        }
        Banner { id: banner }
        Button {
            id: loginButton
            Layout.fillWidth: true
            text: qsTr("Log in")
            highlighted: true
            onClicked: {
                banner.clear()
                api.post("/api/login", { email: email.text, password: password.text }, function(ok, response) {
                    if (!ok) { banner.show(false, response.message); return }
                    password.text = ""
                    app.showHome(response.role)
                })
            }
        }
        Hint { text: qsTr("Students, faculty, staff and security officers. Administrators use the desktop app.") }
    }

    Card {
        spacing: 2
        Button { flat: true; text: qsTr("Create an account"); onClicked: navPush(Qt.resolvedUrl("RegisterPage.qml")) }
        Button { flat: true; text: qsTr("Verify my account"); onClicked: navPush(Qt.resolvedUrl("VerifyPage.qml"), { email: email.text }) }
        Button { flat: true; text: qsTr("Forgot password?"); onClicked: navPush(Qt.resolvedUrl("ResetPage.qml"), { email: email.text }) }
        Button { flat: true; text: qsTr("I'm a visitor - request or show a pass"); onClicked: navPush(Qt.resolvedUrl("VisitorPage.qml")) }
        Button { flat: true; text: qsTr("Connect to a different PC"); onClicked: { api.forget(); app.showConnect() } }
    }
}
