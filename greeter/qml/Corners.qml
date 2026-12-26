// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import Greeter.Core

// Bottom corners: accessibility left, status and power right
Item {
    id: corners
    property var greeter
    property int tallness: Tokens.sizeTargetTouch
    property string expanded
    height: tallness
    PropertyValue { id: wifi; service: "org.freedesktop.NetworkManager"; path: "/org/freedesktop/NetworkManager"; iface: "org.freedesktop.NetworkManager"; name: "WirelessEnabled"; onlyWhen: "RadioFlags" }
    PropertyValue { id: charge; service: "org.freedesktop.UPower"; path: "/org/freedesktop/UPower/devices/DisplayDevice"; iface: "org.freedesktop.UPower.Device"; name: "Percentage"; onlyWhen: "IsPresent" }
    Computer { id: computer }
    component SmallIcon: IconButton { width: corners.tallness; height: corners.tallness; extent: Math.round(corners.tallness * 0.46); inset: 4; tooltip: false; quiet: true }
    SheetColor {
        width: accessibility.width; height: corners.tallness; background_mode: corners.greeter.blurred
        SmallIcon { id: accessibility; character: "accessibility"; hintLabel: qsTr("Accessibility"); chosen: corners.expanded === "accessibility"; onTapped: corners.expanded = chosen ? "" : "accessibility" }
    }
    SheetColor {
        anchors.right: parent.right; width: series.width; height: corners.tallness; background_mode: corners.greeter.blurred
        Row {
            id: series
            Loader { visible: item !== null && item.needed; anchors.verticalCenter: parent.verticalCenter; source: "qrc:/Design/components/KeyboardLayout.qml"; onLoaded: item.shorten = true }
            SmallIcon { visible: Environment.list.length > 1; character: "screen"; hintLabel: qsTr("Desktop"); chosen: corners.expanded === "desktop"; onTapped: corners.expanded = chosen ? "" : "desktop" }
            Item { visible: wifi.isAvailable; width: corners.tallness * 0.8; height: corners.tallness; Character { anchors.centerIn: parent; name: wifi.value ? "wifi" : "wifiOff" } }
            Item { visible: charge.isAvailable; width: corners.tallness * 0.8; height: corners.tallness; Character { anchors.centerIn: parent; name: "battery" } }
            SmallIcon { visible: computer.canPowerOff || computer.canRestart; character: "turnOff"; hintLabel: qsTr("Turn off"); chosen: corners.expanded === "shutdown"; onTapped: corners.expanded = chosen ? "" : "shutdown" }
        }
    }
    Options {
        visible: corners.expanded !== ""
        color: Qt.alpha(Tokens.overlay, 1)
        x: corners.expanded === "accessibility" ? 0 : corners.width - width; y: -height - Tokens.space2
        onChosenCount: { corners.expanded = ""; corners.greeter.takeFocus() }
        entries: corners.expanded === "accessibility" ? [
            { text: qsTr("Larger sign-in"), description: qsTr("Bigger letters and buttons"), character: "searchField", is_on: corners.greeter.too_large, action: () => corners.greeter.too_large = !corners.greeter.too_large },
            { text: qsTr("Higher contrast"), description: qsTr("Solid background behind text"), character: "design", is_on: Settings.contrast, action: () => Settings.apply("contrast", !Settings.contrast) }
        ] : corners.expanded === "desktop" ? Environment.list.map(s => ({ text: s.name, character: "screen", is_on: s.id === Environment.pickedOnes, action: () => { Environment.pickedOnes = s.id; corners.expanded = "" } }))
        : corners.expanded === "shutdown" ? [
            computer.canRestart ? { text: qsTr("Restart"), character: "redo", action: () => computer.reboot() } : null,
            computer.canPowerOff ? { text: qsTr("Turn off"), character: "turnOff", action: () => computer.turnOff() } : null
        ].filter(Boolean) : []
    }
}
