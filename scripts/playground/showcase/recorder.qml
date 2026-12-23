// SPDX-FileCopyrightText: 2026 AppGrid Contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The screen recorder of video.sh: KWin's screencast (the PipeWire node
// showcase/screencast.c asked for, with the pointer in it) into KPipeWire's
// encoder, H.264. Run as qml <this> -- <node> <file> <stop file>; it records
// until the stop file is there, then quits. A QtObject, not an Item: qml
// shows an Item in a window of its own, and it was in the video.
import QtQuick
import org.kde.pipewire.record as PipeWireRecord

QtObject {
    id: root

    readonly property var args: Qt.application.arguments
    readonly property string stopFile: args[args.length - 1]

    property PipeWireRecord.PipeWireRecord record: PipeWireRecord.PipeWireRecord {
        nodeId: Number(root.args[root.args.length - 3])
        output: root.args[root.args.length - 2]
        encoder: PipeWireRecord.PipeWireRecord.H264Main
        Component.onCompleted: {
            start()
            console.log("RECORDER started")
        }
    }
    // The stop file, read as QML reads a file (QML_XHR_ALLOW_FILE_READ).
    property Timer watch: Timer {
        interval: 100
        repeat: true
        running: root.record.state === PipeWireRecord.PipeWireRecord.Recording
        onTriggered: {
            const request = new XMLHttpRequest()
            request.open("GET", "file://" + root.stopFile, false)
            try {
                request.send()
            } catch (e) {
                return
            }
            if (request.responseText.length > 0) {
                stop()
                root.record.stop()
                root.quit.start()
            }
        }
    }
    property Timer quit: Timer {
        interval: 3000
        onTriggered: Qt.quit()
    }
}
