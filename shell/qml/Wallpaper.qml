// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import Shell.Core

Window {
    id: window
    property int below: 0
    required property string screenName
    color: Tokens.underWallpaper
    visible: false
    Component.onCompleted: { Frame.enqueue(window, Frame.Wallpaper); visible = true }
    Image {
        id: custom
        anchors.fill: parent
        source: Settings.wallpaper
        fillMode: Settings.wallpaperFit === "fit" ? Image.PreserveAspectFit : Settings.wallpaperFit === "center" ? Image.Pad : Settings.wallpaperFit === "tile" ? Image.Tile : Image.PreserveAspectCrop
        // Centred and tiled pictures keep their own size
        sourceSize.width: fillMode === Image.Pad || fillMode === Image.Tile ? 0 : window.width * Screen.devicePixelRatio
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
    Proxies { anchors.fill: parent; focus: true; screenName: window.screenName; below: window.below; wallpaper: custom.status === Image.Ready ? custom.source : Tokens.wallpaper }
}
