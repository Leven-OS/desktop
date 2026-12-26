// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import SettingsApp.Core

// Overview: system health, frequent settings and suggestions
SettingsPage {
    id: page
    Loader { id: loadingResult; source: "SoundSettings.qml" }
    readonly property var sound: loadingResult.item
    readonly property var wifiNetwork: Internet.site.find(s => s.status === "attached")
    readonly property bool cable: Internet.cables.some(k => k.status === "attached")
    readonly property bool offlineCount: Internet.loaded && Internet.is_running && !wifiNetwork && !cable
    readonly property var diskFull: Computer.drives.find(d => d.ratio > 0.9)
    readonly property bool success: !offlineCount && !diskFull

    StatusCard {
        isGreen: page.success; character: page.success ? "shield" : "warnings"
        headline: page.success ? qsTr("Everything is fine") : page.offlineCount ? qsTr("You're not connected to the internet") : qsTr("The disk is almost full")
        text: page.success ? Internet.is_running ? qsTr("The internet is connected and the disk has enough space.") : qsTr("The disk has enough space.") : page.offlineCount ? qsTr("Choose a network or plug in a cable.") : qsTr("%1 left. Delete what you don't need, or the system may stop working properly.").arg(page.diskFull.is_vacant)
        TextButton { visible: !page.success; main: true; text: page.offlineCount ? qsTr("Open Internet") : qsTr("Show disk"); onTapped: page.window.page = page.offlineCount ? "internet" : "computer" }
    }

    Group {
        label: qsTr("Most used"); vacant: true
        Row {
            id: tile
            width: parent.width; spacing: 14
            readonly property int single: (width - 2 * spacing) / 3
            StatusTile {
                width: tile.single; enabled: Internet.hasWifi && !Internet.wifiDenied
                character: "wifi"; label: qsTr("Wi-Fi"); is_on: Internet.hasWifi && Internet.wifi
                status: !Internet.hasWifi ? qsTr("Not in this computer") : !Internet.wifi ? qsTr("Turned off") : page.wifiNetwork ? page.wifiNetwork.label : qsTr("Not connected")
                onTapped: Internet.toggleWifi(!Internet.wifi)
            }
            StatusTile {
                readonly property var attachedOne: Bluetooth.mine.find(z => z.is_attached)
                width: tile.single; enabled: Bluetooth.hasAdapter
                character: "bluetooth"; label: qsTr("Bluetooth"); is_on: Bluetooth.hasAdapter && Bluetooth.is_on
                status: !Bluetooth.hasAdapter ? qsTr("Not in this computer") : !Bluetooth.is_on ? qsTr("Turned off") : attachedOne ? attachedOne.label : qsTr("Nothing connected")
                onTapped: Bluetooth.toggle(!Bluetooth.is_on)
            }
            StatusTile {
                width: tile.single
                character: "month"; label: qsTr("Night light"); is_on: Settings.nightMode
                status: is_on ? qsTr("Turned on") : qsTr("Turned off")
                onTapped: Settings.apply("nightMode", !Settings.nightMode)
            }
        }
    }
    Group {
        SliderRow {
            enabled: page.sound !== null && page.sound.output !== null; opacity: enabled ? 1 : 0.45
            character: "sound"; label: qsTr("Volume")
            valueText: page.sound && page.sound.isMuted ? qsTr("Muted") : qsTr("%1 %").arg(page.sound ? page.sound.loudness : 0)
            sliderBar { withoutDefault: true; step: 2; value: page.sound ? page.sound.loudness : 0 }
            onChange: h => page.sound.apply(h)
        }
    }

    Group {
        label: qsTr("You might like")
        CardRow { visible: Accounts.is_running && !Accounts.ja.picture; further: true; character: "person"; label: qsTr("Add a picture to your account"); description: qsTr("You'll see it when signing in."); onTapped: page.window.page = "account" }
        CardRow { further: true; character: "design"; label: qsTr("Change the wallpaper and colors"); description: Settings.dark ? qsTr("The dark look is on.") : qsTr("The light look is on."); onTapped: page.window.page = "design" }
        CardRow { further: true; character: "grid"; label: qsTr("Choose what opens pictures and videos"); onTapped: page.window.page = "app" }
    }
}
