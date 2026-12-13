// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick 2.15
import QtQuick.Controls 2.15 as QQ
import Lomiri.Content 1.3
import Lomiri.Components 1.3 as Lomiri
import Lomiri.Components.Popups 1.3 as Popups

Item {
    id: hub
    signal pauseRequested()
    property var transfer: null
    property string mode: ""
    property bool reading: false
    property bool charged: false
    property bool accepted: false
    property var confirmation: null
    property string notice: ""
    readonly property bool waiting: !!transfer && !reading && !confirmation
    readonly property bool busy: picker.active || waiting || !!confirmation || recovery.visible || controller.saving

    function pick() { choose("pick") }
    function share() { choose("share") }
    function save() { choose("save") }
    function showCopies(justSaved) {
        recovery.justSaved = !!justSaved
        recovery.saved = true
        recovery.open()
    }

    function handoffFailed(noDestination) {
        recovery.saved = false
        recovery.noDestination = noDestination
        recovery.open()
    }

    function choose(action) {
        if (busy || reading || controller.state === "export") return
        pauseRequested()
        notice = ""
        mode = action
        picker.active = true
        picker.forceActiveFocus()
    }

    function notify(text) {
        notice = text
        hideNotice.restart()
    }

    function back() {
        if (controller.saving) return true
        if (recovery.visible) recovery.close()
        else if (picker.active) picker.active = false
        else if (confirmation) decline()
        else if (waiting) abortTransfer()
        else return false
        return true
    }

    function detach() {
        const previous = transfer
        transfer = null
        charged = false
        accepted = false
        reading = false
        return previous
    }

    function abortTransfer() {
        const previous = detach()
        if (previous) previous.state = ContentTransfer.Aborted
    }

    function decline() {
        if (confirmation) Popups.PopupUtils.close(confirmation)
        confirmation = null
        abortTransfer()
    }

    function receive(incoming) {
        if (!incoming || incoming === transfer) return
        if (controller.state === "export" || controller.state === "import" || busy) {
            incoming.state = ContentTransfer.Aborted
            notify(controller.state === "export" ? qsTr("Finish the current export first.")
                                                  : qsTr("Couldn't hand over the file."))
            return
        }
        pauseRequested()
        mode = "receive"
        transfer = incoming
        update()
    }

    function readItem() {
        if (confirmation) Popups.PopupUtils.close(confirmation)
        confirmation = null
        if (!transfer) return
        reading = true
        controller.open(transfer.items[0].url)
    }

    function update() {
        if (!transfer || reading) return
        const state = transfer.state
        const input = mode === "pick" || mode === "receive"
        if (state === ContentTransfer.Aborted || state === ContentTransfer.Finalized) {
            if (confirmation) Popups.PopupUtils.close(confirmation)
            confirmation = null
            if (charged && state === ContentTransfer.Finalized) notify(qsTr("File handed over"))
            if (charged && !accepted && state === ContentTransfer.Aborted) handoffFailed(false)
            detach()
        } else if (input && state === ContentTransfer.Charged && !confirmation) {
            if (transfer.items.length !== 1) {
                notify(qsTr("Choose one video."))
                abortTransfer()
            } else if (mode === "receive" && controller.state !== "home") {
                confirmation = Popups.PopupUtils.open(replaceDialog)
            } else {
                readItem()
            }
        } else if (!input && state === ContentTransfer.InProgress && !charged) {
            charged = true
            transfer.items = [outgoing]
            transfer.state = ContentTransfer.Charged
        } else if (!input && state === ContentTransfer.Charged) {
            accepted = true
        } else if (!input && state === ContentTransfer.Collected) {
            // The receiver now has its own Hub link. It may still ask where to save.
            // Never report successful storage or finalize the receiver's transfer.
            detach()
            notify(qsTr("File handed over"))
        }
    }

    Connections {
        target: ContentHub
        function onImportRequested(transfer) { hub.receive(transfer) }
        function onShareRequested(transfer) { hub.receive(transfer) }
    }
    Connections {
        target: hub.transfer
        function onStateChanged() { hub.update() }
    }
    Connections {
        target: controller
        function onSavedLocally(success) {
            if (success) hub.showCopies(true)
            else hub.notify(qsTr("Free up some space to process this video."))
        }
        function onStateChanged() {
            if (hub.reading && controller.state !== "import") {
                // Finish only once the worker has released the incoming hard link.
                const done = hub.detach()
                if (done) done.finalize()
            }
        }
    }
    ContentItem {
        id: outgoing
        url: controller.resultSource
        name: controller.resultName
    }

    // A media player can open a video, but is not a storage destination.
    Loader {
        id: picker
        anchors.fill: parent
        active: false
        focus: active
        sourceComponent: ContentPeerPicker {
            handler: hub.mode === "pick" ? ContentHandler.Source
                   : hub.mode === "save" ? ContentHandler.Destination : ContentHandler.Share
            contentType: ContentType.Videos
            headerText: hub.mode === "save" ? qsTr("Save a copy") : ""
            customPeerModelLoader: hub.mode === "save" ? destinations : null
            Loader {
                id: destinations
                active: false
                sourceComponent: Item {
                    id: savers
                    property var peers: []
                    ContentPeerModel {
                        handler: ContentHandler.Destination
                        contentType: ContentType.Videos
                        onFindPeersCompleted: {
                            const targets = []
                            for (let i = 0; i < peers.length; ++i) {
                                if (peers[i].appId.indexOf("filemanager.ubports_") === 0)
                                    targets.push(peers[i])
                            }
                            savers.peers = targets
                            if (!targets.length) Qt.callLater(function() {
                                if (picker.active && hub.mode === "save") {
                                    picker.active = false
                                    hub.handoffFailed(true)
                                }
                            })
                        }
                    }
                }
            }
            onCancelPressed: picker.active = false
            onPeerSelected: {
                peer.selectionType = ContentTransfer.Single
                hub.transfer = peer.request()
                picker.active = false
                if (hub.transfer) hub.update()
                else if (hub.mode === "pick") hub.notify(qsTr("Couldn't hand over the file."))
                else hub.handoffFailed(false)
            }
        }
    }

    QQ.Dialog {
        id: recovery
        property bool saved
        property bool justSaved
        property bool noDestination
        parent: QQ.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(ui.px(328), parent.width - ui.px(32))
        implicitWidth: ui.px(328)
        modal: true
        focus: true
        padding: ui.px(16)
        header: null
        background: Rectangle { radius: ui.px(16); color: ui.surface }
        contentItem: Column {
            spacing: ui.px(8)
            Copy {
                text: recovery.saved ? (recovery.justSaved ? qsTr("Copy saved") : qsTr("Clips saved in SovaCut"))
                    : recovery.noDestination ? qsTr("No app is available to save this file.")
                    : qsTr("Couldn't hand over the file.")
                width: parent.width
                medium: true
                size: 18
                horizontalAlignment: Text.AlignHCenter
            }
            Copy {
                text: recovery.saved ? qsTr("Use File Manager to share your clips or move them before uninstalling SovaCut.")
                                     : qsTr("You can keep a copy in SovaCut and share it later from File Manager.")
                color: ui.muted
                wrapMode: Text.Wrap
                width: parent.width
                bottomPadding: ui.px(8)
                horizontalAlignment: Text.AlignHCenter
            }
            ActionButton {
                primary: true
                width: parent.width
                text: recovery.saved ? qsTr("Open folder") : qsTr("Save in SovaCut")
                onClicked: {
                    recovery.close()
                    if (recovery.saved) Qt.openUrlExternally(controller.copiesFolder)
                    else controller.saveLocalCopy()
                }
            }
            ActionButton {
                visible: !recovery.saved
                width: parent.width
                text: recovery.noDestination ? qsTr("Share") : qsTr("Try again")
                onClicked: {
                    recovery.close()
                    Qt.callLater(hub.choose, recovery.noDestination ? "share" : hub.mode)
                }
            }
            ActionButton {
                width: parent.width
                plain: true
                text: qsTr("Close")
                onClicked: recovery.close()
            }
        }
    }
    Component {
        id: replaceDialog
        Popups.Dialog {
            title: qsTr("Open a new video?")
            Lomiri.Button {
                text: qsTr("Keep editing")
                onClicked: hub.decline()
            }
            Lomiri.Button {
                text: qsTr("Open new video")
                onClicked: hub.readItem()
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        visible: hub.waiting
        color: "#CC15161A"
        MouseArea { anchors.fill: parent }
        ActionButton {
            anchors.centerIn: parent
            width: parent.width - ui.px(32)
            text: qsTr("Cancel")
            onClicked: hub.abortTransfer()
        }
    }
    Timer { id: hideNotice; interval: 4500; onTriggered: hub.notice = "" }
    Rectangle {
        visible: hub.notice !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        y: ui.px(60)
        width: Math.min(hub.width - ui.px(32), message.implicitWidth + ui.px(32))
        height: message.implicitHeight + ui.px(24)
        radius: ui.px(12)
        color: ui.surface
        border.color: ui.border
        Copy {
            id: message
            anchors.centerIn: parent
            width: parent.width - ui.px(32)
            horizontalAlignment: Text.AlignHCenter
            text: hub.notice
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        MouseArea { anchors.fill: parent; onClicked: hub.notice = "" }
    }
}
