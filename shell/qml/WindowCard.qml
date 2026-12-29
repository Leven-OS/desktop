// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core

// One window with its live picture, for the panel and the snap offer
PushButton {
    id: card
    property string label
    property var icon
    property string uuid
    property bool dismissed: false
    property bool closable: false
    // Pictures are streamed only while the card is on screen
    property bool live: false
    signal closing()
    width: 212; height: 164
    hintLabel: label
    Icon { id: smallIcon; x: Tokens.space2; y: 9; sourceRef: card.icon; extent: 18 }
    TextLabel { anchors { left: smallIcon.right; right: card.closable ? cross.left : parent.right; leftMargin: Tokens.space2; rightMargin: card.closable ? Tokens.space1 : Tokens.space2; verticalCenter: smallIcon.verticalCenter } elide: Text.ElideRight; text: card.label }
    IconButton { id: cross; visible: card.closable; anchors { right: parent.right; rightMargin: 4 } y: 4; width: 28; height: 28; character: "closeAction"; extent: 14; hintLabel: qsTr("Close"); onTapped: card.closing() }
    Cutout {
        anchors { fill: parent; margins: Tokens.space2; topMargin: 36 }
        Rectangle { anchors.fill: parent; color: Tokens.lowered }
        Icon { visible: !image.item || !image.item.done; anchors.centerIn: parent; sourceRef: card.icon; extent: 48; opacity: card.dismissed ? 0.6 : 1 }
        Loader { id: image; anchors.fill: parent; active: card.live && !card.dismissed && card.uuid !== ""; source: "WindowPreview.qml"; onLoaded: item.window = card.uuid }
    }
}
