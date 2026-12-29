// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Shell.Core

Item {
    id: cast
    signal done()
    property int copied: -1
    property bool taking: false
    readonly property alias draggedOver: dropArea.containsDrag
    signal kept()
    Timer { id: back; interval: 1500; onTriggered: cast.copied = -1 }
    DropArea {
        id: dropArea
        anchors.fill: parent
        onDropped: d => cast.keep(d)
    }
    function keep(d) {
        // Own items must not land here again
        if (d.formats.includes("application/x-leven-shelf")) return
        Computer.clipboard = false
        if (d.hasUrls) Stashed.addFiles(d.urls); else if (d.hasText) Stashed.addText(d.text)
        d.accept(Qt.CopyAction)
        kept()
    }
    function copy(i) { Stashed.copy(i); copied = i; back.restart() }
    function take() { if (Computer.clipboard) clipboard.take() }
    Switching {
        id: switching
        x: Tokens.space3; y: Tokens.space3
        options: [["stashed", qsTr("Items")], ["clipboard", qsTr("Clipboard")]]
        value: Computer.clipboard ? "clipboard" : "stashed"
        onChosenCount: h => Computer.clipboard = h === "clipboard"
    }
    ClipboardStore {
        id: clipboard
        visible: Computer.clipboard
        anchors { left: parent.left; right: parent.right; top: switching.bottom; topMargin: Tokens.space3; bottom: parent.bottom }
        onKept: Computer.clipboard = false
    }
    Flickable {
        visible: !Computer.clipboard
        anchors { left: parent.left; right: parent.right; top: switching.bottom; bottom: note.top; bottomMargin: Tokens.space3 }
        contentHeight: contents.height; clip: true; boundsBehavior: Flickable.StopAtBounds
        Column {
            id: contents
            width: parent.width
            Item {
                width: parent.width; height: 124
                Rectangle {
                    anchors { fill: parent; margins: 20 }
                    radius: Tokens.radiusM; color: dropArea.containsDrag ? Tokens.is_active : Tokens.lowered
                    Character { id: sem; x: Tokens.space5; anchors.verticalCenter: parent.verticalCenter; name: "stash"; tint: Tokens.text2 }
                    TextLabel { anchors { left: sem.right; leftMargin: Tokens.space3; right: parent.right; rightMargin: Tokens.space3; verticalCenter: parent.verticalCenter } wrapMode: Text.Wrap; color: Tokens.text2; text: qsTr("Drag a file, picture or text here") }
                }
            }
            Bar {
                visible: Stashed.count > Stashed.textCount
                width: parent.width; text: qsTr("Files")
                TextButton { id: clearFiles; anchors { right: parent.right; rightMargin: Tokens.space2; verticalCenter: parent.verticalCenter } height: 32; backdrop: "transparent"; hintLabel: qsTr("Remove unpinned"); onTapped: Stashed.emptyOut() }
            }
            Flow {
                id: tile
                x: 20; width: parent.width - 2 * x; spacing: 10
                topPadding: Stashed.count > Stashed.textCount ? Tokens.space4 : 0; bottomPadding: topPadding
                Repeater { model: Stashed; delegate: StashedThing { width: (tile.width - tile.spacing) / 2; copiedOne: cast.copied === index; onCopy: cast.copy(index); onDoPin: Stashed.pin(index); onRemoveButton: Stashed.remove(index); onTaken: yes => cast.taking = yes } }
            }
            Bar {
                visible: Stashed.textCount > 0
                width: parent.width; text: qsTr("Texts")
                TextButton { visible: Stashed.count === Stashed.textCount; anchors { right: parent.right; rightMargin: Tokens.space2; verticalCenter: parent.verticalCenter } height: 32; backdrop: "transparent"; hintLabel: clearFiles.hintLabel; onTapped: Stashed.emptyOut() }
            }
            Column {
                x: Tokens.space3; width: parent.width - 2 * x; spacing: Tokens.space2; topPadding: Tokens.space3
                Repeater { model: Stashed; delegate: StashedThing { texts: true; width: parent.width; copiedOne: cast.copied === index; onCopy: cast.copy(index); onDoPin: Stashed.pin(index); onRemoveButton: Stashed.remove(index); onTaken: yes => cast.taking = yes } }
            }
        }
    }
    TextLabel { id: note; visible: !Computer.clipboard; anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Tokens.space4 } styleName: "male"; wrapMode: Text.Wrap; text: qsTr("Files stay where they are. Items disappear after 7 days unless you keep them.") }
}
