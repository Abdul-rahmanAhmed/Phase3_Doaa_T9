pragma Singleton
import QtQuick

// Colours shared by every screen (same palette as the desktop app).
QtObject {
    readonly property color navy: "#12355b"
    readonly property color blue: "#1d6fa5"
    readonly property color background: "#f4f6fa"
    readonly property color card: "#ffffff"
    readonly property color text: "#1f2933"
    readonly property color muted: "#616e7c"
    readonly property color border: "#d5dbe5"
    readonly property color good: "#1b7f3a"
    readonly property color warn: "#b26a00"
    readonly property color bad: "#c02323"

    readonly property var goodStatuses: ["Active", "Approved", "Paid", "Available", "Completed", "Acknowledged", "Free", "Live"]
    readonly property var warnStatuses: ["Pending", "PendingReview", "Pending Approval", "Reserved", "Nearly Full",
                                         "PaymentPending", "Unpaid", "Raised", "New", "Occupied", "Cancelled", "Draft"]

    function statusColor(status) {
        if (goodStatuses.indexOf(status) >= 0) return good
        if (warnStatuses.indexOf(status) >= 0) return warn
        return bad
    }
}
