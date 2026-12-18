import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Day + hour + minute picker that is easy to use with a thumb.
// `now` is the PC's current time (epoch seconds) so the phone and the PC agree.
ColumnLayout {
    id: field
    property string label: ""
    property real now: Date.now() / 1000
    property int dayOffset: 0
    property int hour: 9
    property int minute: 0
    property int maxDays: 7
    property bool allowNow: false        // offer "Starting now" (e.g. a visitor already at the gate)
    property alias startingNow: nowBox.checked
    spacing: 4
    Layout.fillWidth: true

    // Epoch seconds of the chosen local date and time.
    function epoch() {
        if (allowNow && nowBox.checked) return Math.floor(now)
        var d = new Date(now * 1000)
        d.setHours(0, 0, 0, 0)
        d.setDate(d.getDate() + dayOffset)
        d.setHours(hour, minute, 0, 0)
        return Math.floor(d.getTime() / 1000)
    }
    // Pre-select the next whole hour after `now` + `hoursAhead`.
    function setFromNow(hoursAhead) {
        var d = new Date(now * 1000 + hoursAhead * 3600 * 1000)
        if (d.getMinutes() > 0) d.setHours(d.getHours() + 1, 0, 0, 0)
        var today = new Date(now * 1000); today.setHours(0, 0, 0, 0)
        var day = new Date(d.getTime()); day.setHours(0, 0, 0, 0)
        dayOffset = Math.round((day - today) / 86400000)
        hour = d.getHours()
        minute = 0
    }

    Label { text: field.label; color: Style.muted; font.pixelSize: 13 }
    CheckBox {
        id: nowBox
        visible: field.allowNow
        checked: field.allowNow
        text: qsTr("Starting now")
        Layout.leftMargin: -8
    }
    RowLayout {
        Layout.fillWidth: true
        visible: !(field.allowNow && nowBox.checked)
        spacing: 8
        ComboBox {
            id: day
            Layout.fillWidth: true
            model: {
                var names = ["Today", "Tomorrow"]
                for (var i = 2; i < field.maxDays; ++i) {
                    var d = new Date(field.now * 1000 + i * 86400000)
                    names.push(d.toLocaleDateString(Qt.locale(), "ddd d MMM"))
                }
                return names
            }
            currentIndex: field.dayOffset
            onActivated: field.dayOffset = currentIndex
        }
        SpinBox {
            from: 0; to: 23
            value: field.hour
            editable: true
            textFromValue: function(v) { return (v < 10 ? "0" : "") + v }
            onValueModified: field.hour = value
            Layout.preferredWidth: 120
        }
        ComboBox {
            model: ["00", "15", "30", "45"]
            currentIndex: Math.floor(field.minute / 15)
            onActivated: field.minute = currentIndex * 15
            Layout.preferredWidth: 80
        }
    }
}
