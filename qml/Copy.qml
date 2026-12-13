import QtQuick 2.15

Text {
    property int size: 14
    property bool medium: false
    color: ui.text
    font.family: "Ubuntu"
    font.weight: medium ? Font.Medium : Font.Normal
    font.pixelSize: ui.sp(size)
    textFormat: Text.PlainText
    wrapMode: Text.Wrap
}
