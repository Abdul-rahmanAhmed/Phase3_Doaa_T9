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
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText
            text: api.serverUrl.replace("http://", "").replace(":8765", "")
        }
        TextField {
            id: code
            Layout.fillWidth: true
            placeholderText: qsTr("6-digit pairing code")
            inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText
            maximumLength: 6
        }
        Banner { id: banner }
        Button {
            Layout.fillWidth: true
            text: busy ? qsTr("Connecting...") : qsTr("Connect")
            highlighted: true
            enabled: !busy
            property bool busy: false
            onClicked: {
                Qt.inputMethod.commit()   // take over anything the keyboard is still holding back
                banner.clear()
                var pcAddress = address.text.trim()
                var pairingCode = code.text.replace(/\s/g, "")
                if (pcAddress.length === 0) { banner.show(false, qsTr("Type the PC address shown in the PC's Mobile window.")); return }
                if (!/^[0-9]{6}$/.test(pairingCode)) { banner.show(false, qsTr("The pairing code has 6 digits.")); return }
                busy = true
                api.pair(pcAddress, pairingCode, function(ok, response) {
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
