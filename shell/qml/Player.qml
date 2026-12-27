// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Shell.Core

Item {
    id: cast
    property var media: null
    property var sound: null
    readonly property var p: media && media.je ? media.p : null
    property bool outputs: false
    Timer { interval: 1000; repeat: true; triggeredOnStart: true; running: cast.visible && cast.p !== null && cast.media.isPlaying; onTriggered: cast.p.updatePosition() }
    TextLabel { visible: !cast.p; x: Tokens.space4; y: Tokens.space4; width: parent.width - 2 * x; wrapMode: Text.Wrap; color: Tokens.text2; text: qsTr("Nothing is playing. Start music or a video in any app and you can control it here.") }
    Column {
        visible: cast.p !== null
        x: 20; y: 20; width: parent.width - 2 * x; spacing: Tokens.space3
        Rectangle {
            readonly property int side: Math.max(120, Math.min(parent.width, cast.height - 400))
            width: side; height: side; anchors.horizontalCenter: parent.horizontalCenter; radius: Tokens.radiusM; color: Tokens.lowered; clip: true
            Cutout {
                anchors.fill: parent; visible: wrapper.status === Image.Ready
                Image { id: wrapper; anchors.fill: parent; source: cast.p ? cast.p.artUrl : ""; fillMode: Image.PreserveAspectCrop; asynchronous: true; sourceSize { width: 720; height: 720 } }
            }
            Character { visible: wrapper.status !== Image.Ready; anchors.centerIn: parent; name: "music"; extent: 64; stroke: 1; tint: Tokens.text2 }
        }
        Column {
            width: parent.width; spacing: 2
            TextLabel { width: parent.width; elide: Text.ElideRight; styleName: "headline"; text: cast.p ? cast.p.track : "" }
            TextLabel { width: parent.width; elide: Text.ElideRight; color: Tokens.text2; text: cast.media ? cast.media.artistName : "" }
        }
        Column {
            visible: cast.p !== null && cast.p.length > 0
            width: parent.width
            SliderBar {
                width: parent.width; enabled: cast.p !== null && cast.p.canSeek; hintLabel: qsTr("Position"); withoutDefault: true
                most: 1000; step: 5; value: cast.p && cast.p.length > 0 ? Math.min(1000, Math.round(cast.p.position / cast.p.length * 1000)) : 0
                onChange: h => cast.p.position = Math.round(h / 1000 * cast.p.length)
            }
            Item {
                width: parent.width; height: 18
                TextLabel { styleName: "male"; text: cast.p ? cast.media.time(cast.p.position) : ""; font.features: ({ "tnum": 1 }) }
                TextLabel { anchors.right: parent.right; styleName: "male"; text: cast.p ? cast.media.time(cast.p.length) : ""; font.features: ({ "tnum": 1 }) }
            }
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter; spacing: Tokens.space4
            IconButton { tooltip: false; width: 56; height: 56; character: "previous"; extent: 24; hintLabel: qsTr("Previous"); enabled: cast.p !== null && cast.p.canGoPrevious; onTapped: cast.p.Previous() }
            PushButton { width: 56; height: 56; main: true; hintLabel: cast.media && cast.media.isPlaying ? qsTr("Pause") : qsTr("Play"); onTapped: cast.p.PlayPause(); Character { anchors.centerIn: parent; extent: 26; name: cast.media && cast.media.isPlaying ? "paused" : "play"; tint: Tokens.fillText } }
            IconButton { tooltip: false; width: 56; height: 56; character: "followingSong"; extent: 24; hintLabel: qsTr("Next"); enabled: cast.p !== null && cast.p.canGoNext; onTapped: cast.p.Next() }
        }
        Item {
            visible: cast.sound !== null && cast.sound.output !== null
            width: parent.width; height: Tokens.sizeControl
            IconButton { id: mute; tooltip: false; x: -Tokens.space2; character: cast.sound ? cast.sound.character : "sound"; hintLabel: qsTr("Mute"); onTapped: cast.sound.toggleMute() }
            SliderBar { anchors { left: mute.right; right: parent.right; leftMargin: Tokens.space1 } hintLabel: qsTr("Volume"); withoutDefault: true; step: 2; value: cast.sound ? cast.sound.loudness : 0; onChange: h => cast.sound.apply(h) }
        }
    }
    Column {
        visible: cast.sound !== null && cast.sound.output !== null
        anchors.bottom: parent.bottom; width: parent.width
        SoundOutputs { visible: cast.outputs; width: parent.width; sound: cast.sound }
        Rectangle {
            width: parent.width; height: Tokens.sizeMenuFooter; color: Tokens.bar; bottomLeftRadius: Tokens.radiusL; bottomRightRadius: Tokens.radiusL
        PushButton {
            anchors.fill: parent; inset: Tokens.space1
            hintLabel: qsTr("Choose sound output")
            onTapped: cast.outputs = !cast.outputs
            Character { x: Tokens.space4; anchors.verticalCenter: parent.verticalCenter; name: "output" }
            TextLabel { x: 48; width: parent.width - 96; anchors.verticalCenter: parent.verticalCenter; elide: Text.ElideRight; text: cast.sound && cast.sound.output ? cast.sound.output.description : "" }
            Character { anchors { right: parent.right; rightMargin: Tokens.space4; verticalCenter: parent.verticalCenter } name: cast.outputs ? "down" : "up"; extent: 16 }
        }
        }
    }
}
