// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core

// System accent color, with a custom wallpaper also one taken from it
Group {
    id: group
    readonly property bool ownWallpaper: Settings.wallpaper.toString() !== ""
    readonly property var colors: [["mint", qsTr("Green")], ["blue", qsTr("Blue")], ["purple", qsTr("Purple")], ["raspberry", qsTr("Pink")], ["apricot", qsTr("Orange")], ["stone", qsTr("Gray")]]
    label: qsTr("Color")
    Item {
        width: parent.width; height: 70
        Row {
            x: Tokens.space4 - 4; anchors.verticalCenter: parent.verticalCenter; spacing: Tokens.space2
            Repeater {
                model: group.ownWallpaper ? [["wallpaper", qsTr("From the wallpaper")], ...group.colors] : group.colors
                delegate: PushButton {
                    id: sample
                    required property var modelData
                    width: 46; height: 46
                    hintLabel: modelData[1]; tooltip: true
                    chosen: false
                    Accessible.role: Accessible.RadioButton
                    Accessible.checkable: true
                    Accessible.checked: Settings.tint === modelData[0]
                    onTapped: Settings.apply("tint", modelData[0])
                    Rectangle {
                        anchors { fill: parent; margins: 4 }
                        radius: Tokens.radiusM; color: (Tokens.palettes[sample.modelData[0]] || Tokens.palettes[Settings.wallpaperPalette] || Tokens.palettes.mint).dark.is_on
                        Character { visible: Settings.tint === sample.modelData[0]; anchors.centerIn: parent; name: "checkmark"; stroke: 3; tint: Tokens.shadow }
                    }
                }
            }
        }
        TextLabel { anchors { right: parent.right; rightMargin: Tokens.space4; verticalCenter: parent.verticalCenter } text: { const b = group.colors.find(b => b[0] === Settings.tint); return b ? b[1] : qsTr("From the wallpaper") } }
    }
}
