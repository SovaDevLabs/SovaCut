import QtQuick 2.15
import Lomiri.Components 1.3

QtObject {
    readonly property color background: "#15161A"
    readonly property color surface: "#202228"
    readonly property color video: "#0D0E11"
    readonly property color border: "#393C45"
    readonly property color text: "#F3F4F6"
    readonly property color muted: "#B7BAC4"
    readonly property color accent: "#F6BE72"
    readonly property color ink: "#221707"
    readonly property color error: "#FFA7A0"

    readonly property real scale: units.gu(1) / 8
    readonly property real fontScale: FontUtils.sizeToPixels("medium") / 14
    readonly property var locale: Qt.locale(Qt.locale().name.indexOf("ru") === 0 ? "ru_RU" : "en_US")

    function px(value) { return Math.round(value * scale) }
    function sp(value) { return Math.round(value * fontScale) }
    function time(ms, exact) {
        const tenths = Math.round(ms / (exact ? 100 : 1000)) * (exact ? 1 : 10)
        const seconds = Math.floor(tenths / 10) % 60
        return Math.floor(tenths / 600) + ":" + (seconds < 10 ? "0" : "") + seconds
                + (exact ? locale.decimalPoint + (tenths % 10) : "")
    }
    function size(bytes) { return qsTr("%1 MB").arg((bytes / 1000000).toLocaleString(locale, "f", 1)) }
    function limit(mb) { return qsTr("%1 MB").arg(mb) }
}
