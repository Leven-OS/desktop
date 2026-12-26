// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core

// Miniature desktop with a window and panel as the given choice would look
Item {
    id: preview
    property bool dark: Tokens.dark
    property bool spaces: Tokens.spaces
    property bool wholeWindow: false
    property bool dock: Settings.panelDock
    readonly property var colors: Tokens.palettes[Tokens.palettes[Tokens.tint] ? Tokens.tint : "mint"][dark ? "dark" : "light"]
    readonly property int m: spaces ? 5 : 0
    readonly property int r: spaces ? Math.min(6, Tokens.radiusL) : 0
    clip: true
    Image { anchors.fill: parent; source: Settings.wallpaper.toString() !== "" && custom.status === Image.Ready ? "" : Tokens.wallpaper; fillMode: Image.PreserveAspectCrop; sourceSize.width: 560; asynchronous: true; retainWhileLoading: true }
    Image { id: custom; anchors.fill: parent; source: Settings.wallpaper; fillMode: Image.PreserveAspectCrop; sourceSize.width: 560; asynchronous: true }
    Repeater {
        model: preview.wholeWindow ? 2 : 1
        delegate: Rectangle {
            required property int index
            readonly property real half: (preview.width - 3 * preview.m) / 2
            x: preview.wholeWindow ? preview.m + index * (half + preview.m) : preview.width * 0.3
            y: preview.wholeWindow ? preview.m : 16
            width: preview.wholeWindow ? half : preview.width * 0.56
            height: preview.wholeWindow ? panel.y - 2 * preview.m : panel.y - 28
            radius: preview.wholeWindow ? preview.r : Math.min(6, Tokens.radiusL)
            color: preview.colors.backdrop
            Rectangle { width: parent.width * 0.28; height: parent.height; topLeftRadius: parent.radius; bottomLeftRadius: parent.radius; color: Qt.alpha(preview.colors.sidebarSurface, 1) }
            Column {
                x: parent.width * 0.28 + 9; y: 12; spacing: 6
                Repeater { model: 4; delegate: Rectangle { required property int index; width: [0.3, 0.52, 0.38, 0.46][index] * parent.parent.width; height: 3; radius: 1; color: index === 0 ? preview.colors.accent : preview.colors.text; opacity: index === 0 ? 1 : 0.55 } }
            }
        }
    }
    Rectangle {
        id: panel
        width: preview.dock ? 78 : parent.width - 2 * preview.m; height: 13; x: (parent.width - width) / 2; y: parent.height - height - (preview.dock ? 5 : preview.m)
        radius: preview.dock ? Math.min(6, Tokens.radiusL) : preview.r; color: preview.colors.backdrop
        Row {
            x: 5; anchors.verticalCenter: parent.verticalCenter; spacing: 4
            Repeater { model: 5; delegate: Rectangle { required property int index; width: 7; height: 7; radius: 1.5; color: index === 0 ? preview.colors.accent : preview.colors.text; opacity: index === 0 ? 1 : 0.45 } }
        }
        Rectangle { anchors { right: parent.right; rightMargin: 5; verticalCenter: parent.verticalCenter } width: 12; height: 3; radius: 1; color: preview.colors.text; opacity: 0.7 }
    }
}
