// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQml
import Design
import Design.Core
import Shell.Core

QtObject {
    id: main
    readonly property int space: Tokens.space
    onSpaceChanged: Windows.setSpace(space)
    Component.onCompleted: Windows.setSpace(space)
    readonly property Instantiator wallpapers: Instantiator {
        model: Application.screens
        delegate: Wallpaper { required property var modelData; screen: modelData; screenName: modelData.name; below: Tokens.panelDimension + 2 * Tokens.space }
    }
    readonly property Instantiator panels: Instantiator {
        model: Application.screens
        delegate: Panel { required property var modelData; screen: modelData; sound: main.sound; microphone: main.microphone; status: main.status; media: main.media; management: main.management; menu: main.iconMenu }
    }
    readonly property var first: {
        const name = Frame.is_active
        for (let i = 0; i < panels.count; i++) { const p = panels.objectAt(i); if (p && p.screen.name === name) return p }
        return panels.count > 0 ? panels.objectAt(0) : null
    }
    readonly property Menu menu: Menu { fromEdge: main.first ? main.first.barX : 0 }
    readonly property Status status: Status {}
    // Sound depends on a Plasma part; without it only the volume disappears
    property var sound: null
    readonly property Loader soundLoader: Loader { source: "ShellSound.qml"; onLoaded: main.sound = item }
    readonly property Connections keyCaps: Connections { target: Computer; function onLoudness(o) { if (main.sound) o === 0 ? main.sound.toggleMute() : main.sound.add(o) } }
    readonly property Quick quick: Quick { sound: main.sound; status: main.status; fromEdge: main.fromRight }
    property var microphone: null
    readonly property Loader microphoneLoader: Loader { source: "ShellMicrophone.qml"; onLoaded: main.microphone = item }
    readonly property int fromRight: first ? first.width - first.barX - first.barWidth : 0
    property var management: null
    property var media: null
    readonly property Loader notificationLoader: Loader { source: "ShellNotifications.qml"; onLoaded: main.management = item }
    readonly property Loader mediaLoader: Loader { source: "ShellMedia.qml"; onLoaded: main.media = item }
    readonly property Loader sessionLoader: Loader { source: "Session.qml"; onLoaded: main.shutdown.session = item }
    readonly property Shutdown shutdown: Shutdown {}
    readonly property Instantiator response: Instantiator { model: 0; delegate: KeyFeedback {} }
    readonly property Connections notice: Connections {
        target: Notice
        function onReveal(character, text, value, most) {
            if (value >= 0 && Computer.quickSettingsOpen) return
            main.response.model = 1
            main.response.object.reveal(character, text, value, most)
        }
    }
    // Use Instantiator, a Loader outside a window would keep the window hidden
    readonly property Instantiator programQuestion: Instantiator { model: Object.keys(ProgramQuestions.ted).length > 0 ? 1 : 0; delegate: ProgramQuestion {} }
    // A stranger's file: asked about, unless that would disturb
    readonly property var offer: Sharing.offer
    readonly property bool watched: Picture.who.length > 0
    // Rejections in a row, then the question also offers to turn sharing off
    property int refusals: 0
    readonly property string offerId: offer.id ?? ""
    onOfferIdChanged: if (watched && offerId !== "") Sharing.answer(offerId, false)
    readonly property Instantiator nearbyQuestion: Instantiator {
        model: main.offerId !== "" && !main.watched && !Settings.doNotDisturb && Computer.topStatus !== 2 ? 1 : 0
        delegate: NearbyQuestion {
            offer: main.offer; offerStop: main.refusals >= 2
            onAnswered: yes => main.refusals = yes ? 0 : main.refusals + 1
        }
    }
    readonly property IconMenu iconMenu: IconMenu { abovePanel: main.first ? Tokens.panelDimension + Tokens.space : 0 }
    readonly property Sidebar sidebar: Sidebar { sound: main.sound; media: main.media; management: main.management }
    readonly property Island island: Island { management: main.management }
    readonly property TilingBar toolRow: TilingBar {}
    readonly property Tiling tiling: Tiling {}
    readonly property SnapAssist snapAssist: SnapAssist {}
    readonly property GlyphSelection chars: GlyphSelection {}
}
