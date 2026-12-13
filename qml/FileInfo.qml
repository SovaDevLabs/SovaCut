import QtQuick 2.15

Column {
    property alias filename: nameLabel.text
    property alias details: detailsLabel.text
    width: parent.width
    spacing: ui.px(4)
    Copy {
        id: nameLabel
        width: parent.width
        medium: true
        size: 16
        wrapMode: Text.NoWrap
        elide: Text.ElideMiddle
    }
    Copy {
        id: detailsLabel
        width: parent.width
        color: ui.muted
        size: 12
    }
}
