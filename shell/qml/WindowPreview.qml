// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.pipewire as PipeWire
import org.kde.taskmanager as TaskManager

// Live image of a window or screen; separate file so missing Plasma part keeps the panel
Item {
    id: preview
    property string window
    property string screen
    readonly property bool done: sourceRef.ready
    TaskManager.ScreencastingRequest { id: request; uuid: preview.window; outputName: preview.screen }
    PipeWire.PipeWireSourceItem { id: sourceRef; anchors.fill: parent; nodeId: request.nodeId; opacity: ready ? 1 : 0 }
}
