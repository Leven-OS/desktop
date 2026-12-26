// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Shell.Core

// Computer state from system services; missing things are shown nowhere
QtObject {
    readonly property PropertyValue wifi: PropertyValue { service: "org.freedesktop.NetworkManager"; path: "/org/freedesktop/NetworkManager"; iface: "org.freedesktop.NetworkManager"; name: "WirelessEnabled"; onlyWhen: "RadioFlags" }
    readonly property PropertyValue bluetooth: PropertyValue { service: "org.bluez"; path: "/org/bluez/hci0"; iface: "org.bluez.Adapter1"; name: "Powered" }
    readonly property PropertyValue charge: PropertyValue { service: "org.freedesktop.UPower"; path: "/org/freedesktop/UPower/devices/DisplayDevice"; iface: "org.freedesktop.UPower.Device"; name: "Percentage"; onlyWhen: "IsPresent" }
    readonly property PropertyValue power: PropertyValue { service: "org.freedesktop.UPower"; path: "/org/freedesktop/UPower/devices/DisplayDevice"; iface: "org.freedesktop.UPower.Device"; name: "State"; onlyWhen: "IsPresent" }
    readonly property int battery: charge.isAvailable ? Math.round(charge.value) : -1
    // UPower: 1 = charging, 4 = full, both on cable
    readonly property bool charging: power.isAvailable && (power.value === 1 || power.value === 4)
}
