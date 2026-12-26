// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Environment.HeldLock

// kscreenlocker looks for the English property and signal names, do not rename
Item {
    id: root
    property bool viewVisible: false
    property bool suspendToRamSupported: false
    property bool suspendToDiskSupported: false
    property string notification
    signal suspendToDisk()
    signal suspendToRam()
    signal clearPassword()
    signal notificationRepeated()
    onClearPassword: contents.erase()
    HeldLock { id: contents; anchors.fill: parent; canSuspend: root.suspendToRamSupported; onSuspend: root.suspendToRam() }
}
