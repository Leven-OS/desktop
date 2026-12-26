// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQml

// Screen splits: x, y, w, h, name; order must match the trees in kwin/shared.js
QtObject {
    readonly property var list: [
        [[0, 0, 1, 1, qsTr("Whole screen")]],
        [[0, 0, 0.5, 1, qsTr("Left half")], [0.5, 0, 0.5, 1, qsTr("Right half")]],
        [[0, 0, 0.65, 1, qsTr("Wide left part")], [0.65, 0, 0.35, 1, qsTr("Narrow right part")]],
        [[0, 0, 1 / 3, 1, qsTr("Left third")], [1 / 3, 0, 1 / 3, 1, qsTr("Middle third")], [2 / 3, 0, 1 / 3, 1, qsTr("Right third")]],
        [[0, 0, 0.5, 1, qsTr("Left half")], [0.5, 0, 0.5, 0.5, qsTr("Top right quarter")], [0.5, 0.5, 0.5, 0.5, qsTr("Bottom right quarter")]],
        [[0, 0, 0.5, 0.5, qsTr("Top left quarter")], [0.5, 0, 0.5, 0.5, qsTr("Top right quarter")], [0, 0.5, 0.5, 0.5, qsTr("Bottom left quarter")], [0.5, 0.5, 0.5, 0.5, qsTr("Bottom right quarter")]]
    ]
}
