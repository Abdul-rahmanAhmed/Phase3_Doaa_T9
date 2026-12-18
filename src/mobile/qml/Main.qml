import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Root of the Erkenly mobile app: decides between pairing, login and the
// home screen of the signed-in role, and shows short toast messages.
ApplicationWindow {
    id: window
    width: 400
    height: 820
    visible: true
    title: "Erkenly"
    color: Style.background
    Material.theme: Material.Light
    Material.primary: Style.navy
    Material.accent: Style.blue

    // Lists and limits sent by the PC (violation types, payment methods, PC time ...).
    property var meta: ({ violationTypes: [], locations: [], landmarks: [], paymentMethods: [], outcomes: [],
                          now: Date.now() / 1000, graceMinutes: 20, maxLeadHours: 24, maxHours: 12 })

    function loadMeta() {
        api.get("/api/meta", {}, function(ok, response) { if (ok) window.meta = response })
    }
    function showConnect() { stack.clear(); stack.push(connectComponent) }
    function showLogin() { stack.clear(); stack.push(loginComponent) }
    function showHome(role) {
        loadMeta()
        stack.clear()
        stack.push(role === "security" ? securityComponent : campusComponent)
    }
    function logout() {
        api.post("/api/logout", {}, function() { window.showLogin() })
    }
    function toast(text) {
        toastLabel.text = text
        toastPopup.open()
        toastTimer.restart()
    }

    StackView {
        id: stack
        anchors.fill: parent
    }

    // The Android back button goes back one screen instead of closing the app.
    onClosing: function(close) {
        if (stack.depth > 1) {
            close.accepted = false
            stack.pop()
        }
    }

    Component.onCompleted: {
        if (!api.paired) { showConnect(); return }
        loadMeta()
        api.get("/api/me", {}, function(ok, response) {
            if (ok) window.showHome(response.role)
            else if (api.paired) window.showLogin()
        })
    }

    Connections {
        target: api
        function onConnectionLost(message) {
            window.showConnect()
            window.toast(qsTr("The PC no longer recognises this phone. Pair it again."))
        }
    }

    Component { id: connectComponent; ConnectPage {} }
    Component { id: loginComponent; LoginPage {} }
    Component { id: campusComponent; CampusHome {} }
    Component { id: securityComponent; SecurityHome {} }

    Popup {
        id: toastPopup
        x: (window.width - width) / 2
        y: window.height - height - 90
        width: Math.min(window.width - 32, toastLabel.implicitWidth + 32)
        padding: 12
        closePolicy: Popup.NoAutoClose
        background: Rectangle { color: "#323232"; radius: 8; opacity: 0.94 }
        contentItem: Label { id: toastLabel; color: "white"; wrapMode: Text.Wrap }
        Timer { id: toastTimer; interval: 3500; onTriggered: toastPopup.close() }
    }
}
