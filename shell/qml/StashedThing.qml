// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Shell.Core

// One stashed item: file tile or text card; click copies, drag takes it out
Item {
    id: vec
    required property int index
    required property string label
    required property string description
    required property url address
    required property string text
    required property url picture
    required property string marker
    required property bool pinned
    required property bool exists
    property bool texts: false
    property bool copiedOne: false
    property bool marked: false
    property bool canKeep: true
    property string keep: vec.pinned ? qsTr("Unpin") : qsTr("Keep")
    property string removeButton_: qsTr("Remove from shelf")
    signal copy()
    signal doPin()
    signal removeButton()
    signal taken(bool yes)
    readonly property bool revealActions: above.hovered || marked || pin.activeFocus || remove.activeFocus
    visible: texts === (text !== "")
    height: texts ? 62 : 142
    PushButton {
        id: card
        anchors.fill: parent
        backdrop: Tokens.card; chosen: vec.marked; quiet: true
        hintLabel: vec.label + ", " + qsTr("copy")
        opacity: vec.exists ? 1 : 0.55
        onTapped: vec.copy()
        Cutout {
            visible: !vec.texts
            anchors.fill: parent
            Rectangle {
                width: parent.width; height: parent.height - 38; color: Tokens.lowered
                Image { anchors.fill: parent; source: vec.picture; sourceSize { width: 400; height: 220 } fillMode: Image.PreserveAspectCrop; asynchronous: true }
                Icon { visible: vec.picture == ""; anchors.centerIn: parent; extent: 48; sourceRef: vec.marker }
            }
        }
        Column {
            anchors { left: parent.left; right: parent.right; leftMargin: Tokens.space3; rightMargin: vec.texts ? action.width + Tokens.space3 : Tokens.space3; bottom: parent.bottom; bottomMargin: 10 }
            TextLabel {
                width: parent.width; elide: vec.texts ? Text.ElideRight : Text.ElideMiddle; styleName: vec.texts ? "emphasis" : "text"
                text: !vec.texts && vec.copiedOne ? qsTr("Copied") : vec.label
                color: !vec.texts && vec.copiedOne ? Tokens.accent : Tokens.text
            }
            TextLabel { visible: vec.texts; width: parent.width; styleName: "male"; elide: Text.ElideRight; text: vec.copiedOne ? qsTr("Copied, now paste it elsewhere") : vec.description; color: vec.copiedOne ? Tokens.accent : Tokens.text2 }
        }
    }
    HoverHandler { id: above }
    Rectangle { visible: !vec.texts && (vec.revealActions || vec.pinned); anchors.fill: action; radius: Tokens.radiusS; color: Tokens.overlay }
    Row {
        id: action
        anchors { right: parent.right; rightMargin: vec.texts ? Tokens.space2 : 6 }
        y: vec.texts ? Math.round((vec.height - height) / 2) : 6
        Repeater {
            model: vec.exists ? Math.min(2, Sharing.targets.length) : 0
            delegate: IconButton {
                required property int index
                readonly property var receiver: Sharing.targets[index] ?? ({})
                visible: vec.revealActions || activeFocus; width: 32; height: 32; extent: 16; character: "phone"
                hintLabel: qsTr("Send to %1").arg(receiver.name ?? "")
                onTapped: vec.text !== "" ? Sharing.sendText(receiver.id, vec.text) : Sharing.send(receiver.id, [vec.address])
            }
        }
        IconButton { id: pin; visible: vec.canKeep && (vec.revealActions || vec.pinned); tooltip: false; width: 32; height: 32; extent: 16; character: "doPin"; chosen: vec.pinned; hintLabel: vec.keep; onTapped: vec.doPin() }
        IconButton { id: remove; visible: vec.revealActions; tooltip: false; width: 32; height: 32; extent: 14; character: "closeAction"; hintLabel: vec.removeButton_; onTapped: vec.removeButton() }
    }
    DragHandler { target: null; onActiveChanged: if (active) card.grabToImage(o => { vec.Drag.imageSource = o.url; vec.Drag.active = true }); else vec.Drag.active = false }
    Drag.dragType: Drag.Automatic
    Drag.onDragStarted: taken(true)
    Drag.onDragFinished: taken(false)
    Drag.supportedActions: Qt.CopyAction
    Drag.mimeData: vec.text ? { "text/plain": vec.text, "application/x-leven-shelf": "1" } : { "text/uri-list": vec.address.toString(), "application/x-leven-shelf": "1" }
}
