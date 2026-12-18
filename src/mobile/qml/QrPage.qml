import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Full-screen QR code to show at the gate.
AppPage {
    property string qr: ""
    property string details: ""
    title: qsTr("QR pass")

    Card {
        Image {
            Layout.fillWidth: true
            Layout.preferredHeight: width
            source: qr.length > 0 ? "image://qr/" + encodeURIComponent(qr) : ""
            sourceSize: Qt.size(720, 720)
            fillMode: Image.PreserveAspectFit
            smooth: false
        }
        Label { text: details; wrapMode: Text.Wrap; Layout.fillWidth: true; color: Style.text }
        Hint { text: qsTr("Turn the screen brightness up and hold the code in front of the gate scanner.") }
    }
}
