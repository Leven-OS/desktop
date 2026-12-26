// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design

Rectangle {
    id: music
    property var media: null
    readonly property var p: media && media.je ? media.p : null
    visible: p !== null
    width: 400; height: 68; radius: Tokens.radiusL; color: Tokens.lockscreen
    Cutout {
        id: decoration
        x: 10; anchors.verticalCenter: parent.verticalCenter; width: 48; height: 48
        Rectangle { anchors.fill: parent; color: Tokens.button }
        Image { id: wrapper; anchors.fill: parent; source: music.p ? music.p.artUrl : ""; fillMode: Image.PreserveAspectCrop; asynchronous: true; sourceSize { width: 96; height: 96 } }
        Character { visible: wrapper.status !== Image.Ready; anchors.centerIn: parent; name: "music"; tint: Tokens.text2 }
    }
    Column {
        anchors { left: decoration.right; right: buttonList.left; leftMargin: Tokens.space3; rightMargin: Tokens.space2; verticalCenter: parent.verticalCenter }
        TextLabel { width: parent.width; elide: Text.ElideRight; styleName: "emphasis"; text: music.p ? music.p.track : "" }
        TextLabel { width: parent.width; elide: Text.ElideRight; styleName: "male"; color: Tokens.text2; text: music.media ? music.media.artistName : "" }
    }
    Row {
        id: buttonList
        anchors { right: parent.right; rightMargin: Tokens.space2; verticalCenter: parent.verticalCenter }
        IconButton { tooltip: false; character: "previous"; hintLabel: qsTr("Previous"); enabled: music.p !== null && music.p.canGoPrevious; onTapped: music.p.Previous() }
        IconButton { tooltip: false; character: music.media && music.media.isPlaying ? "paused" : "play"; extent: 22; hintLabel: music.media && music.media.isPlaying ? qsTr("Pause") : qsTr("Play"); onTapped: music.p.PlayPause() }
        IconButton { tooltip: false; character: "followingSong"; hintLabel: qsTr("Next"); enabled: music.p !== null && music.p.canGoNext; onTapped: music.p.Next() }
    }
}
