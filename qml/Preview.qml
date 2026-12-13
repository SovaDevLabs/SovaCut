import QtQuick 2.15
import QtQuick.Controls 2.15 as QQ
import QtMultimedia 5.15
import Lomiri.Components 1.3 as Lomiri

Rectangle {
    id: view
    property bool result: false
    readonly property int minimum: result ? 0 : controller.start
    readonly property int maximum: result ? controller.resultDuration : controller.end
    readonly property bool playing: media.playbackState === MediaPlayer.PlayingState
    readonly property bool ready: !failed && media.hasVideo && (!controller.hasAudio || media.hasAudio)
                                  && output.sourceRect.width > 0
                                  && media.duration > 0 && media.status !== MediaPlayer.InvalidMedia
    property bool failed: false
    property bool finished: false
    readonly property int position: finished ? maximum : Math.max(minimum, Math.min(maximum, media.position))
    readonly property url movie: result ? controller.resultSource : controller.source

    width: parent.width
    height: Math.round(width * 9 / 16)
    color: ui.video
    radius: ui.px(12)

    function pause() { if (playing) media.pause() }
    function seek(ms) {
        pause()
        finished = ms >= maximum
        media.seek(Math.max(minimum, Math.min(ms, maximum - 1)))
    }
    function reload() {
        media.stop()
        media.source = ""
        failed = false
        finished = false
        media.source = movie
        media.pause()
    }
    function toggle() {
        if (playing) {
            pause()
        } else if (ready) {
            if (finished || media.position >= maximum || media.position < minimum)
                seek(minimum)
            media.play()
        }
    }

    Component.onCompleted: reload()
    onReadyChanged: {
        if (!result && controller.state === "editor") controller.setPreviewReady(ready)
        if (ready && !playing && media.position < minimum) seek(minimum)
    }
    Timer {
        interval: 12000
        running: !view.failed && !view.ready
        onTriggered: view.failed = true
    }
    MediaPlayer {
        id: media
        notifyInterval: 35
        audioRole: MediaPlayer.VideoRole
        onError: view.failed = true
        onStatusChanged: {
            if (status === MediaPlayer.InvalidMedia) view.failed = true
            if (status === MediaPlayer.EndOfMedia) view.finished = true
        }
        onPositionChanged: {
            if (view.playing && position >= view.maximum) {
                pause()
                view.finished = true
            }
        }
    }
    VideoOutput {
        id: output
        anchors.fill: parent
        source: media
        fillMode: VideoOutput.PreserveAspectFit
        orientation: view.result ? 0 : controller.rotation
        flushMode: VideoOutput.LastFrame
        visible: !view.failed
    }

    // Round the four corners without requiring a second GPU pass over every frame.
    Rectangle {
        anchors.fill: parent
        anchors.margins: -ui.px(8)
        border.width: ui.px(8)
        border.color: ui.background
        radius: view.radius + border.width
        color: "transparent"
    }

    QQ.AbstractButton {
        anchors.fill: parent
        visible: view.ready
        Accessible.name: view.playing ? qsTr("Pause") : qsTr("Play")
        onClicked: view.toggle()
        background: Rectangle {
            color: "transparent"
            radius: view.radius
            border.width: parent.visualFocus ? ui.px(2) : 0
            border.color: ui.accent
        }
        contentItem: Item {
            Rectangle {
                x: ui.px(8)
                y: parent.height - height - ui.px(8)
                width: ui.px(40)
                height: width
                radius: width / 2
                color: "#C00D0E11"
                Lomiri.Icon {
                    anchors.centerIn: parent
                    width: ui.px(22)
                    height: width
                    color: "white"
                    name: view.playing ? "media-playback-pause" : "media-playback-start"
                }
            }
        }
    }
    QQ.BusyIndicator {
        anchors.centerIn: parent
        running: !view.ready && !view.failed
    }
    Column {
        visible: view.failed
        anchors.centerIn: parent
        width: parent.width - ui.px(24)
        spacing: ui.px(4)
        Copy {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            color: ui.error
            text: qsTr("Couldn't play this video.")
        }
        ActionButton {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Try again")
            onClicked: view.reload()
        }
    }
}
