// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core

// Dark or light look with preview, in Settings also switching by time of day
Row {
    id: options
    property int breadth: Tokens.sizePreviewWidth
    property int previewHeight: Tokens.sizePreviewHeight
    property bool byClock: false
    spacing: Tokens.space4
    function choose(dark) { Settings.apply("themeScheduled", false); Settings.apply("dark", dark) }
    Choice { width: options.breadth; previewHeight: options.previewHeight; text: qsTr("Dark"); chosen: Settings.dark && !Settings.themeScheduled; onTapped: options.choose(true); Preview { anchors.fill: parent; dark: true } }
    Choice { width: options.breadth; previewHeight: options.previewHeight; text: qsTr("Light"); chosen: !Settings.dark && !Settings.themeScheduled; onTapped: options.choose(false); Preview { anchors.fill: parent; dark: false } }
    Choice {
        id: alternating
        visible: options.byClock
        width: options.breadth; previewHeight: options.previewHeight; text: qsTr("By time of day"); chosen: Settings.themeScheduled
        onTapped: if (!Settings.themeScheduled) { Settings.apply("themeLast", ""); Settings.apply("themeScheduled", true) }
        Preview { anchors.fill: parent; dark: false }
        Item {
            anchors { right: parent.right; top: parent.top; bottom: parent.bottom } width: parent.width / 2; clip: true
            Preview { anchors { right: parent.right; top: parent.top; bottom: parent.bottom } width: 2 * parent.width; dark: true }
        }
    }
}
