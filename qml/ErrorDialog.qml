import QtQuick 2.15
import QtQuick.Controls 2.15 as QQ

QQ.Dialog {
    id: box
    signal pickRequested()
    readonly property string code: controller.error
    readonly property bool reopen: ["read", "format", "tooLong", "resolution", "video", "audio", "short"].indexOf(code) !== -1
    parent: QQ.Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(ui.px(328), parent.width - ui.px(32))
    padding: ui.px(16)
    modal: true
    focus: true
    header: null
    background: Rectangle { radius: ui.px(16); color: ui.surface }

    function reason() {
        switch (code) {
        case "format": return qsTr("Choose an MP4 video encoded with H.264.")
        case "read": return qsTr("Couldn't read this video.")
        case "tooLong": return qsTr("Choose a video up to 10 minutes and 500 MB.")
        case "resolution": return qsTr("Choose a video up to 1920 × 1080 or 1080 × 1920.")
        case "video": return qsTr("Choose an 8-bit SDR video at up to 60 fps.")
        case "audio": return qsTr("Choose a video with mono or stereo AAC audio, or no audio.")
        case "short": return qsTr("The video must be at least 1 second long.")
        case "space": return qsTr("Free up some space to process this video.")
        case "limit": return qsTr("Shorten the clip or choose a larger size.")
        case "interrupted": return qsTr("Export was interrupted. You can try again.")
        case "busy": return qsTr("Finish the current export first.")
        default: return qsTr("Couldn't export the clip.")
        }
    }

    onCodeChanged: {
        if (code) open()
        else close()
    }
    onClosed: controller.clearError()

    contentItem: Column {
        spacing: ui.px(16)
        Copy {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            color: ui.error
            size: 16
            text: box.reason()
        }
        ActionButton {
            width: parent.width
            primary: true
            text: box.reopen ? qsTr("Open another video")
                : box.code === "limit" ? qsTr("Back to trim")
                : box.code === "busy" ? qsTr("Dismiss") : qsTr("Try again")
            onClicked: {
                const code = box.code
                const choose = box.reopen || (code === "space" && controller.importError)
                box.close()
                if (choose) box.pickRequested()
                else if (["space", "export", "interrupted"].indexOf(code) >= 0) controller.startExport()
            }
        }
    }
}
