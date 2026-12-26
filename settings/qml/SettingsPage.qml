// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core

// Settings page: title and sibling pages from the window, reset to default look at the bottom
CardPage {
    id: page
    readonly property var window: Window.window
    readonly property var neighbors: window && window.neighbors ? window.neighbors : []
    property bool canRestoreLook: false
    headline: window && window.pageHeading ? window.pageHeading : ""
    hasBack: cast !== "" || !!window && window.subpage === true
    onBack: if (cast === "" && window) window.back()
    beside: [
        Switching { visible: page.neighbors.length > 0; options: page.neighbors; value: page.window ? page.window.page : ""; onChosenCount: h => page.window.page = h },
        TextButton { visible: page.canRestoreLook && !Settings.defaultLook; character: "back"; text: qsTr("Restore default look"); onTapped: Settings.restoreDefaultLook() }
    ]
}
