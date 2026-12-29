// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQml

// One item in the island: notification, job, timer or alarm
QtObject {
    property bool isValid: false
    // Higher goes first, older wins ties
    property int fontWeight: 0
    property double od: Date.now()
    property string icon
    property string character
    property string headline
    property string text
    // 0 to 1, -1 = unknown
    property real ratio: -1
    property bool isLarge: false
    // Auto-hide delay, 0 = never
    property int forTime: 0
    property var buttonList: []
    // Only in the opened island: what exactly, more lines and more buttons
    property string what
    property var facts: []
    property var moreButtons: []
    property bool canOpen: false
    signal change()
    function open_up() {}
    function ranOut() {}
    onIsValidChanged: change()
    onFontWeightChanged: change()
}
