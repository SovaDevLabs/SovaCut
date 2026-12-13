import QtQuick 2.15
import QtQuick.Controls 2.15 as QQ
import Lomiri.Components 1.3 as Lomiri

Column {
    id: timeline
    required property var preview
    readonly property alias editingPoint: fine.visible
    readonly property int duration: Math.max(1000, controller.duration)
    readonly property int grip: ui.px(14)
    readonly property real span: width - 2 * grip
    readonly property real leftEdge: grip + span * controller.start / duration
    readonly property real rightEdge: grip + span * controller.end / duration
    spacing: ui.px(8)
    width: parent.width

    function startOfRange(isRight) { return isRight ? controller.start + 1000 : 0 }
    function endOfRange(isRight) { return isRight ? duration : controller.end - 1000 }
    function setPoint(isRight, requested) {
        const bounded = Math.min(endOfRange(isRight), Math.max(startOfRange(isRight), requested))
        if (isRight) controller.setEnd(bounded)
        else controller.setStart(bounded)
        preview.seek(isRight ? controller.end : controller.start)
    }
    function step(isRight, direction) {
        setPoint(isRight, (isRight ? controller.end : controller.start) + direction * 100)
    }

    Rectangle {
        width: parent.width
        height: ui.px(48)
        color: ui.video
        radius: ui.px(6)
        Row {
            anchors.fill: parent
            anchors.leftMargin: timeline.grip
            anchors.rightMargin: timeline.grip
            Repeater {
                model: 6
                Image {
                    asynchronous: true
                    source: controller.thumbnails[index] || ""
                    width: timeline.span / 6
                    height: parent.height
                    fillMode: Image.PreserveAspectCrop
                    clip: true
                }
            }
        }
        Repeater {
            model: 2
            Rectangle {
                x: index ? timeline.rightEdge : 0
                height: parent.height
                width: index ? parent.width - x : timeline.leftEdge
                color: "#A615161A"
            }
        }
        Rectangle {
            x: timeline.leftEdge - timeline.grip
            width: timeline.rightEdge - timeline.leftEdge + timeline.grip * 2
            height: parent.height
            color: "transparent"
            radius: ui.px(5)
            border.width: ui.px(2)
            border.color: ui.accent
        }
        Rectangle {
            width: ui.px(2)
            height: parent.height + ui.px(8)
            anchors.verticalCenter: parent.verticalCenter
            x: timeline.grip + timeline.span * timeline.preview.position / timeline.duration - width / 2
            color: "white"
            radius: width / 2
        }
        Repeater {
            id: handles
            model: 2
            Rectangle {
                readonly property bool isRight: index === 1
                readonly property int value: isRight ? controller.end : controller.start
                width: timeline.grip
                height: parent.height
                x: isRight ? timeline.rightEdge : timeline.leftEdge - width
                color: ui.accent
                radius: ui.px(4)
                activeFocusOnTab: true
                border.color: ui.text
                border.width: activeFocus ? ui.px(2) : 0
                Rectangle {
                    anchors.centerIn: parent
                    width: ui.px(2)
                    height: parent.height * 0.38
                    radius: width / 2
                    color: ui.ink
                }
                Accessible.role: Accessible.Slider
                Accessible.name: isRight ? qsTr("End") : qsTr("Start")
                Accessible.description: qsTr("%1, from %2 to %3").arg(ui.time(value, true))
                    .arg(ui.time(timeline.startOfRange(isRight), true))
                    .arg(ui.time(timeline.endOfRange(isRight), true))
                Accessible.onIncreaseAction: timeline.step(isRight, 1)
                Accessible.onDecreaseAction: timeline.step(isRight, -1)
                Keys.onLeftPressed: timeline.step(isRight, -1)
                Keys.onRightPressed: timeline.step(isRight, 1)
            }
        }
        MouseArea {
            anchors.fill: parent
            preventStealing: true
            property int handle: -1
            property real originX
            property int originMs
            property bool moved
            function scrub(x) {
                timeline.preview.seek((x - timeline.grip) / timeline.span * timeline.duration)
            }
            onPressed: {
                timeline.preview.pause()
                const startX = timeline.leftEdge - timeline.grip / 2
                const endX = timeline.rightEdge + timeline.grip / 2
                const leftDistance = Math.abs(mouse.x - startX)
                const rightDistance = Math.abs(mouse.x - endX)
                const nearLeft = leftDistance <= Math.max(ui.px(24), ui.px(48) - startX)
                const nearRight = rightDistance <= Math.max(ui.px(24), ui.px(48) - width + endX)
                handle = nearLeft && (!nearRight || leftDistance <= rightDistance) ? 0 : nearRight ? 1 : -1
                if (handle >= 0) {
                    handles.itemAt(handle).forceActiveFocus()
                    originX = mouse.x
                    originMs = handle ? controller.end : controller.start
                    moved = false
                } else scrub(mouse.x)
            }
            onPositionChanged: {
                if (handle === -1) scrub(mouse.x)
                else {
                    if (!moved && Math.abs(mouse.x - originX) < ui.px(2)) return
                    moved = true
                    const value = originMs + (mouse.x - originX) * timeline.duration / timeline.span
                    const rounded = value >= timeline.duration ? timeline.duration : Math.round(value / 100) * 100
                    timeline.setPoint(handle === 1, rounded)
                }
            }
            onReleased: {
                // A tap within the extended handle target still previews its frame.
                if (handle >= 0 && !moved) scrub(mouse.x)
            }
        }
    }

    Row {
        width: parent.width
        spacing: ui.px(6)
        Repeater {
            model: 3
            QQ.AbstractButton {
                property bool middle: index === 1
                property int value: index === 0 ? controller.start
                                 : index === 1 ? controller.end - controller.start : controller.end
                width: (timeline.width - 2 * parent.spacing) / 3
                height: Math.max(ui.px(56), title.height + stamp.height + ui.px(15))
                enabled: !middle
                Accessible.name: title.text + " " + stamp.text
                Accessible.role: middle ? Accessible.StaticText : Accessible.Button
                onClicked: {
                    timeline.preview.pause()
                    fine.isRight = index === 2
                    fine.open()
                }
                background: Rectangle {
                    color: parent.middle ? "transparent" : parent.down ? ui.border : ui.surface
                    radius: ui.px(8)
                    border.width: parent.visualFocus ? ui.px(2) : 0
                    border.color: ui.accent
                }
                contentItem: Column {
                    spacing: ui.px(3)
                    topPadding: (parent.height - title.height - stamp.height - spacing) / 2
                    Copy {
                        id: title
                        text: [qsTr("Start"), qsTr("Clip"), qsTr("End")][index]
                        color: ui.muted
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                    }
                    Copy {
                        id: stamp
                        text: ui.time(value, true)
                        medium: true
                        size: 16
                        color: index === 1 ? ui.text : ui.accent
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: ui.sp(11)
                        wrapMode: Text.NoWrap
                    }
                }
            }
        }
    }

    QQ.Dialog {
        id: fine
        property bool isRight
        modal: true
        parent: QQ.Overlay.overlay
        anchors.centerIn: parent
        implicitWidth: ui.px(328)
        width: Math.min(implicitWidth, parent.width - ui.px(32))
        padding: ui.px(16)
        focus: true
        background: Rectangle { radius: ui.px(16); color: ui.surface }
        header: null
        contentItem: Column {
            spacing: ui.px(12)
            Copy {
                text: fine.isRight ? qsTr("Adjust end") : qsTr("Adjust start")
                width: fine.availableWidth
                size: 20
                medium: true
                horizontalAlignment: Text.AlignHCenter
            }
            Copy {
                text: ui.time(fine.isRight ? controller.end : controller.start, true)
                size: 28
                medium: true
                anchors.horizontalCenter: parent.horizontalCenter
            }
            Row {
                width: parent.width
                spacing: ui.px(8)
                Repeater {
                    model: [-1, 1]
                    ActionButton {
                        width: (parent.width - parent.spacing) / 2
                        text: qsTr("%1 s").arg((index === 0 ? "−" : "+") + (0.1).toLocaleString(ui.locale, "f", 1))
                        enabled: index ? (fine.isRight ? controller.end : controller.start) < timeline.endOfRange(fine.isRight)
                                       : (fine.isRight ? controller.end : controller.start) > timeline.startOfRange(fine.isRight)
                        selected: true
                        autoRepeat: true
                        onClicked: timeline.step(fine.isRight, modelData)
                    }
                }
            }
            ActionButton {
                text: qsTr("Done")
                width: parent.width
                primary: true
                onClicked: fine.close()
            }
        }
    }
}
