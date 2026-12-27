// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design

// Miniature login screen: centered card or large user pictures
Item {
    id: n
    property bool household: false
    // Custom style: picture and how much to darken it
    property url background_mode
    property int darkening: 30
    readonly property bool custom: background_mode.toString() !== ""
    readonly property color sheetColor: Qt.alpha(Tokens.palettes[Tokens.palettes[Tokens.tint] ? Tokens.tint : "mint"].dark.backdrop, household ? 1 : 0.92)
    readonly property var segments: Tokens.palettes[Tokens.palettes[Tokens.tint] ? Tokens.tint : "mint"].dark
    clip: true
    Image { anchors.fill: parent; source: n.custom ? n.background_mode : Tokens.wallpaper; fillMode: Image.PreserveAspectCrop; sourceSize.width: 640; asynchronous: true; retainWhileLoading: true }
    Rectangle { anchors.fill: parent; color: Tokens.shadow; opacity: n.custom ? n.darkening / 100 : n.household ? 0.46 : 0.2 }
    component Field: Rectangle { height: 9; radius: 2; color: n.segments.text; opacity: 0.22 }
    component Individual: Rectangle { radius: 2; color: n.segments.accent }

    Text { visible: !n.household; anchors.horizontalCenter: parent.horizontalCenter; y: n.height * 0.09; text: "10:24"; color: Tokens.fillText; font { family: Tokens.strongFont; pixelSize: Math.round(n.height * 0.19); weight: Tokens.weightClock } }
    Rectangle {
        visible: !n.household
        anchors.horizontalCenter: parent.horizontalCenter; y: n.height * 0.39; width: 84; height: n.height * 0.38; radius: 4; color: n.sheetColor
        Individual { anchors.horizontalCenter: parent.horizontalCenter; y: parent.height * 0.13; width: parent.height * 0.42; height: width }
        Field { x: 8; width: parent.width - 16; anchors { bottom: parent.bottom; bottomMargin: 8 } }
    }
    Row { visible: !n.household; anchors.horizontalCenter: parent.horizontalCenter; y: n.height * 0.84; spacing: 4; Repeater { model: 3; Rectangle { width: 24; height: 11; radius: 2; color: n.sheetColor; Individual { x: 2; y: 2; width: 7; height: 7; radius: 1 } } } }

    Text { visible: n.household; x: 12; y: 6; text: "10:24"; color: Tokens.fillText; font { family: Tokens.strongFont; pixelSize: Math.round(n.height * 0.12); weight: Tokens.weightClock } }
    Row {
        visible: n.household
        anchors.horizontalCenter: parent.horizontalCenter; y: n.height * 0.24; height: n.height * 0.62; spacing: 5
        Repeater {
            model: 4
            Rectangle {
                required property int index
                readonly property bool isLarge: index === 0
                width: isLarge ? 74 : 40; height: parent.height * (isLarge ? 1 : 0.76); anchors.verticalCenter: parent ? parent.verticalCenter : undefined; radius: 4; color: n.sheetColor; clip: true
                Individual { width: parent.width; height: parent.height * (parent.isLarge ? 0.7 : 0.8); radius: 0; topLeftRadius: 4; topRightRadius: 4; opacity: [1, 0.8, 0.65, 0.5][parent.index] }
                Field { visible: parent.isLarge; x: 6; width: parent.width - 12; anchors { bottom: parent.bottom; bottomMargin: 7 } }
            }
        }
    }
}
