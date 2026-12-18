import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// First screen: pair this phone with the Erkenly desktop app on the PC.
AppPage {
    title: qsTr("Connect to your PC")

    Card {
        SectionTitle { text: qsTr("Erkenly works through your PC") }
        Hint {
            text: qsTr("All data lives in the Erkenly desktop app. On the PC press the \"Mobile\" button and "
                       + "\"Turn on\", then type the address and pairing code it shows. The phone and the PC must "
                       + "be on the same Wi-Fi.")
        }
        TextField {
            id: address
            Layout.fillWidth: true
            placeholderText: qsTr("PC address, e.g. 192.168.1.20")
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhUrlCharactersOnly
            text: api.serverUrl.replace("http://", "").replace(":8765", "")
        }
        TextField {
            id: code
            Layout.fillWidth: true
            placeholderText: qsTr("6-digit pairing code")
            inputMethodHints: Qt.ImhDigitsOnly
            maximumLength: 6
        }
        Banner { id: banner }
        Button {
            Layout.fillWidth: true
            text: busy ? qsTr("Connecting...") : qsTr("Connect")
            highlighted: true
            enabled: !busy && address.text.length > 0 && code.text.length === 6
            property bool busy: false
            onClicked: {
                busy = true
                banner.clear()
                api.pair(address.text, code.text, function(ok, response) {
                    busy = false
                    if (!ok) { banner.show(false, response.message); return }
                    app.loadMeta()
                    app.showLogin()
                    app.toast(qsTr("Connected to the PC."))
                })
            }
        }
    }
}
