// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design

PushButton {
    id: p
    property string character
    property bool arrow: false
    property bool expanded: false
    backdrop: Tokens.lockscreen
    width: series.width + 2 * Tokens.space4; height: 46
    Row {
        id: series
        anchors.centerIn: parent; spacing: Tokens.space3
        Character { anchors.verticalCenter: parent.verticalCenter; name: p.character }
        TextLabel { anchors.verticalCenter: parent.verticalCenter; styleName: "emphasis"; text: p.hintLabel }
        Character { visible: p.arrow; anchors.verticalCenter: parent.verticalCenter; name: p.expanded ? "up" : "toRight"; extent: 14; tint: Tokens.text2 }
    }
}
