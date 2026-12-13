import QtQuick 2.15
import QtQuick.Templates 2.15 as T
import Lomiri.Components 1.3 as Lomiri

T.AbstractButton {
    id: button

    property string symbol
    property bool primary: false
    property bool plain: false
    property bool compact: false
    property bool selected: false
    property bool danger: false
    readonly property color foreground: primary ? ui.ink : danger ? ui.error
                                                   : selected ? ui.accent : ui.text
    readonly property int iconSpace: symbol ? ui.px(20) + (text ? ui.px(8) : 0) : 0

    implicitHeight: Math.max(ui.px(primary ? 56 : 48), label.implicitHeight + ui.px(16))
    implicitWidth: Math.max(ui.px(48), label.implicitWidth + iconSpace + ui.px(plain ? 8 : 24))
    focusPolicy: Qt.StrongFocus
    Accessible.name: text
    opacity: enabled ? 1 : 0.45
    Keys.onReturnPressed: clicked()

    background: Rectangle {
        color: button.primary ? (button.down ? Qt.darker(ui.accent, 1.15) : ui.accent)
             : button.down ? ui.border : button.plain ? "transparent"
             : button.selected ? "#332B22" : ui.surface
        radius: ui.px(12)
        border.width: button.visualFocus ? ui.px(2) : (button.selected ? ui.px(1) : 0)
        border.color: button.visualFocus ? ui.text : ui.accent
    }

    contentItem: Item {
        Row {
            anchors.centerIn: parent
            spacing: ui.px(8)
            Lomiri.Icon {
                visible: button.symbol !== ""
                name: button.symbol
                width: ui.px(20)
                height: width
                color: button.foreground
                anchors.verticalCenter: parent.verticalCenter
            }
            Copy {
                id: label
                visible: text !== ""
                width: Math.min(implicitWidth, Math.max(0, button.width - button.iconSpace - ui.px(8)))
                anchors.verticalCenter: parent.verticalCenter
                text: button.text
                color: button.foreground
                medium: true
                size: button.compact ? 14 : 16
                horizontalAlignment: Text.AlignHCenter
            }
        }
    }
}
