import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// "My permit": digital permit with its QR code (FR-12, FR-13).
TabPage {
    id: tab
    readonly property var me: home ? home.me : ({})
    readonly property var permit: me.permit || null
    function refresh() {}   // the data comes from home.me

    Banner {
        visible: (tab.me.unpaidFines || 0) > 0
        ok: false
        message: qsTr("You have %1 unpaid fine(s), %2 outstanding. Overdue fines suspend your permit.")
                 .arg(tab.me.unpaidFines || 0).arg(tab.me.outstandingText || "")
        MouseArea { anchors.fill: parent; onClicked: tab.home.showTab(3) }
    }

    Card {
        visible: tab.permit !== null
        RowLayout {
            Layout.fillWidth: true
            SectionTitle { text: qsTr("Permit %1").arg(tab.permit ? tab.permit.id : ""); Layout.topMargin: 0 }
            StatusChip { status: tab.permit ? tab.permit.status : "" }
        }
        Image {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Math.min(parent.width, 260)
            Layout.preferredHeight: Layout.preferredWidth
            source: tab.permit ? "image://qr/" + encodeURIComponent(tab.permit.qr) : ""
            sourceSize: Qt.size(520, 520)
            smooth: false
            MouseArea { anchors.fill: parent; onClicked: tab.openPass() }
        }
        Button {
            Layout.fillWidth: true
            highlighted: true
            text: qsTr("Show full-screen QR pass")
            onClicked: tab.openPass()
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: Style.text
            textFormat: Text.StyledText
            text: tab.permit
                  ? qsTr("<b>Type:</b> %1<br><b>RFID card:</b> %2<br><b>Issued:</b> %3<br><b>Valid until:</b> %4<br><b>Vehicles:</b> %5")
                    .arg(tab.permit.type).arg(tab.permit.rfid).arg(tab.permit.issuedText).arg(tab.permit.expiresText)
                    .arg(tab.permit.vehicles.length > 0 ? tab.permit.vehicles.join(", ") : "-")
                  : ""
        }
        Banner {
            ok: false
            message: tab.permit && tab.permit.status === "Suspended"
                     ? qsTr("Suspended because of overdue fines. Pay them under Fines to restore access.") : ""
        }
        Hint { text: qsTr("At the gate you can tap your university RFID card or show this QR code - both identify the same permit.") }
    }

    Card {
        visible: tab.permit === null && (tab.me.name || "").length > 0
        SectionTitle { text: qsTr("No permit yet"); Layout.topMargin: 0 }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: Style.text
            text: qsTr("Register a vehicle and pay the fee. Once the parking administration approves it, your permit "
                       + "appears here, linked to your university RFID card %1 and a unique QR code.").arg(tab.me.rfid || "-")
        }
        Button {
            Layout.fillWidth: true
            highlighted: true
            text: qsTr("Register a vehicle")
            onClicked: tab.home.navPush(Qt.resolvedUrl("RegisterVehiclePage.qml"))
        }
    }

    Card {
        SectionTitle { text: qsTr("My account"); Layout.topMargin: 0 }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: Style.text
            textFormat: Text.StyledText
            text: qsTr("<b>%1</b> (%2)<br>University ID: %3<br>E-mail: %4")
                  .arg(tab.me.name || "").arg(tab.me.category || "").arg(tab.me.universityId || "").arg(tab.me.email || "")
        }
    }

    function openPass() {
        if (!permit) return
        home.navPush(Qt.resolvedUrl("QrPage.qml"), {
            qr: permit.qr,
            details: qsTr("Permit %1 - %2\nHolder: %3\nRFID card: %4\nValid until: %5")
                     .arg(permit.id).arg(permit.status).arg(me.name).arg(permit.rfid).arg(permit.expiresText)
        })
    }
}
