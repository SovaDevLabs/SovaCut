import QtQuick 2.15
import QtQuick.Controls 2.15 as QQ

QQ.ApplicationWindow {
    id: app
    width: ui.px(360)
    height: ui.px(800)
    title: "SovaCut"
    visible: true
    color: ui.background
    background: Rectangle { color: ui.background }

    Style { id: ui }
    readonly property string screenName: controller.state
    readonly property bool editing: screenName === "editor"
    readonly property bool exporting: screenName === "export"
    readonly property bool result: screenName === "result"
    readonly property bool waiting: screenName === "import"

    function pauseVideo() {
        if (body.item && body.item.preview) body.item.preview.pause()
    }
    function feedback() {
        pauseVideo()
        Qt.openUrlExternally(feedbackUrl)
    }
    function back() {
        if (hub.back()) return
        pauseVideo()
        if (waiting) controller.cancel()
        else if (result) controller.backToTrim()
        else if (exporting || (editing && controller.dirty)) confirm.open()
        else if (editing) controller.close()
    }

    onActiveChanged: if (!active) pauseVideo()
    onScreenNameChanged: {
        confirm.close()
        scroll.contentY = 0
    }
    onClosing: {
        if (hub.busy || screenName !== "home") {
            close.accepted = false
            back()
        }
    }
    Shortcut {
        sequences: [StandardKey.Back, "Escape"]
        enabled: !confirm.visible && !message.visible && !(body.item && body.item.editingPoint)
        onActivated: app.back()
    }

    Item {
        id: page
        width: Math.min(parent.width, ui.px(480))
        height: parent.height
        anchors.horizontalCenter: parent.horizontalCenter
        enabled: !hub.busy
        readonly property real margin: ui.px(16)

        Item {
            id: header
            width: parent.width
            height: Math.max(ui.px(56), heading.implicitHeight + ui.px(12))
            ActionButton {
                id: backButton
                plain: true
                visible: app.editing || app.result || app.exporting
                symbol: "back"
                x: ui.px(2)
                anchors.verticalCenter: parent.verticalCenter
                Accessible.name: app.result ? qsTr("Back to trim") : qsTr("Back")
                onClicked: app.back()
            }
            Copy {
                id: heading
                anchors.verticalCenter: parent.verticalCenter
                x: backButton.visible ? backButton.x + backButton.width : page.margin
                width: parent.width - x - page.margin
                text: app.editing ? qsTr("Trim") : app.result ? qsTr("Clip ready")
                      : app.exporting ? qsTr("Export") : app.title
                size: backButton.visible ? 20 : 24
                medium: true
                elide: Text.ElideRight
                wrapMode: Text.NoWrap
            }
        }

        Flickable {
            id: scroll
            anchors.top: header.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: footer.top
            anchors.bottomMargin: ui.px(12)
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: width
            contentHeight: body.height + ui.px(12)
            interactive: contentHeight > height
            QQ.ScrollBar.vertical: QQ.ScrollBar { }

            Loader {
                id: body
                x: page.margin
                width: parent.width - 2 * x
                sourceComponent: app.editing ? editPage : app.result ? resultPage
                               : app.waiting || app.exporting ? progressPage : homePage
            }
        }

        Loader {
            id: footer
            x: page.margin
            width: parent.width - 2 * x
            anchors.bottom: parent.bottom
            anchors.bottomMargin: ui.px(12)
            sourceComponent: app.editing ? editBar : app.result ? resultBar
                           : app.waiting || app.exporting ? progressBar : homeBar
        }
    }

    Component {
        id: homePage
        Item {
            implicitHeight: Math.max(scroll.height - ui.px(12), intro.height + ui.px(24))
            Column {
                id: intro
                anchors.centerIn: parent
                width: parent.width
                spacing: ui.px(12)
                Image {
                    source: "qrc:/icon.svg"
                    width: ui.px(96)
                    height: width
                    sourceSize.width: width
                    anchors.horizontalCenter: parent.horizontalCenter
                }
                Copy {
                    text: qsTr("Trim videos before sharing")
                    width: Math.min(parent.width, ui.sp(260))
                    anchors.horizontalCenter: parent.horizontalCenter
                    horizontalAlignment: Text.AlignHCenter
                    topPadding: ui.px(8)
                    size: 28
                    medium: true
                }
                Copy {
                    text: qsTr("Trim and compress on your phone")
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    color: ui.muted
                    size: 16
                }
            }
        }
    }
    Component {
        id: homeBar
        Column {
            spacing: ui.px(8)
            ActionButton {
                width: parent.width
                text: qsTr("Saved clips")
                visible: controller.hasCopies
                onClicked: hub.showCopies()
            }
            ActionButton {
                text: qsTr("Open video")
                symbol: "document-open"
                width: parent.width
                primary: true
                onClicked: hub.pick()
            }
            ActionButton {
                width: parent.width
                text: qsTr("Send feedback")
                plain: true
                compact: true
                onClicked: app.feedback()
            }
        }
    }
    Component {
        id: editPage
        Column {
            property alias preview: player
            property alias editingPoint: timeline.editingPoint
            spacing: ui.px(16)
            FileInfo {
                filename: controller.name
                details: qsTr("%1 × %2 · %3 · %4").arg(controller.width).arg(controller.height)
                    .arg(ui.time(controller.duration, false)).arg(ui.size(controller.bytes))
            }
            Preview { id: player }
            ActionButton {
                visible: player.failed
                text: qsTr("Open another video")
                width: parent.width
                onClicked: hub.pick()
            }
            Timeline { id: timeline; preview: player }
            Column {
                width: parent.width
                spacing: ui.px(8)
                Copy {
                    width: parent.width
                    text: qsTr("Maximum file size")
                    size: 16
                    medium: true
                }
                Row {
                    width: parent.width
                    spacing: ui.px(8)
                    Repeater {
                        model: [25, 10]
                        ActionButton {
                            width: (parent.width - parent.spacing) / 2
                            text: ui.limit(modelData)
                            selected: controller.limit === modelData
                            symbol: selected ? "tick" : ""
                            Accessible.role: Accessible.RadioButton
                            Accessible.checked: selected
                            onClicked: controller.setLimit(modelData)
                        }
                    }
                }
                Copy {
                    text: qsTr("A smaller file may reduce quality")
                    color: ui.muted
                    width: parent.width
                }
            }
        }
    }
    Component {
        id: editBar
        ActionButton {
            primary: true
            text: qsTr("Export MP4")
            enabled: !!body.item && !!body.item.preview && body.item.preview.ready
            onClicked: {
                app.pauseVideo()
                controller.startExport()
            }
        }
    }
    Component {
        id: resultPage
        Column {
            property alias preview: clip
            spacing: ui.px(16)
            Preview { id: clip; result: true }
            FileInfo {
                filename: controller.resultName
                details: qsTr("MP4 · %1 · %2").arg(ui.time(controller.resultDuration, false))
                    .arg(ui.size(controller.resultBytes))
            }
        }
    }
    Component {
        id: resultBar
        Column {
            spacing: ui.px(8)
            ActionButton {
                width: parent.width
                primary: true
                text: qsTr("Share")
                symbol: "share"
                onClicked: {
                    app.pauseVideo()
                    hub.share()
                }
            }
            ActionButton {
                width: parent.width
                text: qsTr("Save a copy")
                symbol: "document-save"
                onClicked: {
                    app.pauseVideo()
                    hub.save()
                }
            }
            Grid {
                width: parent.width
                columns: newVideo.implicitWidth + sendFeedback.implicitWidth > width ? 1 : 2
                ActionButton {
                    id: newVideo
                    width: parent.width / parent.columns
                    text: qsTr("New video")
                    compact: true
                    plain: true
                    onClicked: {
                        app.pauseVideo()
                        hub.pick()
                    }
                }
                ActionButton {
                    id: sendFeedback
                    width: parent.width / parent.columns
                    text: qsTr("Send feedback")
                    compact: true
                    plain: true
                    onClicked: app.feedback()
                }
            }
        }
    }
    Component {
        id: progressPage
        Item {
            implicitHeight: Math.max(scroll.height - ui.px(12), statusColumn.height + ui.px(24))
            Column {
                id: statusColumn
                anchors.centerIn: parent
                width: parent.width
                spacing: ui.px(12)
                Copy {
                    text: app.waiting ? qsTr("Opening video…") : qsTr("Exporting clip")
                    size: 24
                    medium: true
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                }
                Copy {
                    visible: app.exporting
                    text: qsTr("%1 · up to %2").arg(ui.time(controller.end - controller.start, true))
                        .arg(ui.limit(controller.limit))
                    color: ui.muted
                    size: 16
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                }
                Timer {
                    running: app.waiting
                    interval: 500
                    onTriggered: spinner.delayed = true
                }
                QQ.BusyIndicator {
                    id: spinner
                    property bool delayed: false
                    running: app.waiting ? delayed : controller.progress < 0
                    visible: running
                    anchors.horizontalCenter: parent.horizontalCenter
                }
                Item {
                    width: parent.width
                    visible: app.exporting && controller.progress >= 0
                    height: Math.max(percent.height, ui.px(32))
                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: percent.left
                        anchors.rightMargin: ui.px(12)
                        anchors.verticalCenter: parent.verticalCenter
                        radius: height / 2
                        height: ui.px(8)
                        color: ui.border
                        Rectangle {
                            width: parent.width * Math.max(0, controller.progress) / 100
                            height: parent.height
                            color: ui.accent
                            radius: parent.radius
                        }
                    }
                    Copy {
                        id: percent
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("%1%").arg(controller.progress)
                        medium: true
                        size: 16
                    }
                }
                Copy {
                    visible: app.exporting
                    text: controller.stage === "encoding" ? qsTr("Encoding")
                        : controller.stage === "checking" ? qsTr("Checking file")
                        : controller.stage === "retry" ? qsTr("Reducing file size…") : qsTr("Preparing")
                    width: parent.width
                    color: ui.muted
                    horizontalAlignment: Text.AlignHCenter
                }
            }
        }
    }
    Component {
        id: progressBar
        Column {
            spacing: ui.px(16)
            Copy {
                width: parent.width
                visible: app.exporting
                horizontalAlignment: Text.AlignHCenter
                color: ui.muted
                text: qsTr("Stay on this screen until the export is complete.")
            }
            ActionButton {
                width: parent.width
                text: qsTr("Cancel")
                onClicked: app.back()
            }
        }
    }

    QQ.Dialog {
        id: confirm
        parent: QQ.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(ui.px(328), parent.width - ui.px(32))
        modal: true
        focus: true
        padding: ui.px(16)
        header: null
        background: Rectangle { radius: ui.px(16); color: ui.surface }
        contentItem: Column {
            spacing: ui.px(8)
            Copy {
                text: app.exporting ? qsTr("Cancel export?") : qsTr("Close this video?")
                width: parent.width
                medium: true
                size: 20
                horizontalAlignment: Text.AlignHCenter
            }
            Copy {
                visible: !app.exporting
                text: qsTr("Your edits to this clip will be cleared.")
                width: parent.width
                color: ui.muted
                horizontalAlignment: Text.AlignHCenter
            }
            ActionButton {
                text: app.exporting ? qsTr("Keep exporting") : qsTr("Keep editing")
                primary: true
                width: parent.width
                onClicked: confirm.close()
            }
            ActionButton {
                text: app.exporting ? qsTr("Cancel export") : qsTr("Close")
                width: parent.width
                danger: true
                onClicked: {
                    confirm.close()
                    if (app.exporting) controller.cancel()
                    else if (app.editing) controller.close()
                }
            }
        }
    }

    ErrorDialog {
        id: message
        onPickRequested: hub.pick()
    }

    Hub {
        id: hub
        anchors.fill: parent
        z: 100
        onPauseRequested: app.pauseVideo()
    }
}
