// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import Shell.Core

Window {
    id: window
    property bool main: false
    property int below: 0
    color: Tokens.underWallpaper
    visible: false
    Component.onCompleted: { Frame.enqueue(window, Frame.Wallpaper); visible = true }
    Image {
        id: custom
        anchors.fill: parent
        source: Settings.wallpaper
        fillMode: Settings.wallpaperFit === "fit" ? Image.PreserveAspectFit : Settings.wallpaperFit === "center" ? Image.Pad : Settings.wallpaperFit === "tile" ? Image.Tile : Image.PreserveAspectCrop
        sourceSize.width: window.width * Screen.devicePixelRatio
        asynchronous: true
    }
    Image {
        // Our wallpaper by color, also the fallback for a missing or broken image
        anchors.fill: parent
        visible: custom.status !== Image.Ready
        source: Tokens.wallpaper
        fillMode: Image.PreserveAspectCrop
        sourceSize.width: window.width * Screen.devicePixelRatio
        asynchronous: true
        retainWhileLoading: true
    }
    Loader { anchors.fill: parent; active: window.main; focus: true; sourceComponent: Proxies { focus: true; below: window.below; wallpaper: custom.status === Image.Ready ? custom.source : Tokens.wallpaper } }
}
