// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design

PushButton {
    id: c
    property var person
    property Item background_mode
    property int tallness: Tokens.sizeTargetTouch
    property bool onlyPicture: false
    hintLabel: person.name
    height: tallness + 2 * 7; width: onlyPicture ? height : tallness + 7 + Tokens.space3 + name.width + 18
    // The glass lies under the button surface so hover stays visible
    SheetColor { z: -1; parent: c; anchors.fill: parent; background_mode: c.background_mode }
    Avatar { x: 7; y: 7; extent: c.tallness; picture: c.person.picture; name: c.person.name }
    TextLabel { id: name; visible: !c.onlyPicture; x: c.tallness + 7 + Tokens.space3; anchors.verticalCenter: parent.verticalCenter; styleName: "emphasis"; text: c.person.name }
}
