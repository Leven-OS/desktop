// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import Shell.Core

// Clipboard history in Stash; nothing is remembered until enabled
Item {
    id: cast
    signal kept()
    readonly property bool isOn: Settings.clipboardHistory
    function take() { if (isOn && Clipboards.count > 0) { list.currentIndex = 0; list.positionViewAtBeginning(); list.forceActiveFocus() } else if (!isOn) turnOn.forceActiveFocus() }
    function copy(i) { Clipboards.copy(i); Computer.closeUp() }

    Column {
        visible: !cast.isOn || Clipboards.count === 0
        anchors { left: parent.left; right: parent.right; margins: Tokens.space5; verticalCenter: parent.verticalCenter; verticalCenterOffset: -Tokens.space5 }
        spacing: Tokens.space3
        Character { anchors.horizontalCenter: parent.horizontalCenter; name: "copy"; extent: 32; tint: Tokens.text2 }
        TextLabel { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; styleName: "headline"; text: cast.isOn ? qsTr("Nothing copied yet") : qsTr("Clipboard history is off") }
        TextLabel {
            width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; color: Tokens.text2
            text: cast.isOn ? qsTr("Copy a text or a picture and it will appear here.") : qsTr("When on, you can go back to the last 50 texts and pictures you copied. They disappear after 24 hours and when you sign out. Passwords that a password manager marks as secret are not kept.")
        }
        TextButton { id: turnOn; visible: !cast.isOn; anchors.horizontalCenter: parent.horizontalCenter; main: true; hintLabel: qsTr("Turn on"); onTapped: Settings.apply("clipboardHistory", true) }
    }
    ListView {
        id: list
        visible: cast.isOn && Clipboards.count > 0
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: bottomPart.top; leftMargin: Tokens.space3; rightMargin: Tokens.space3 }
        clip: true; boundsBehavior: Flickable.StopAtBounds; spacing: Tokens.space2
        model: Clipboards
        keyNavigationEnabled: true
        Keys.onReturnPressed: cast.copy(currentIndex)
        Keys.onEnterPressed: cast.copy(currentIndex)
        Keys.onDeletePressed: Clipboards.remove(currentIndex)
        delegate: StashedThing {
            width: ListView.view.width; texts: text !== ""
            marked: ListView.isCurrentItem && list.activeFocus
            canKeep: texts
            keep: qsTr("Keep on the shelf")
            removeButton_: qsTr("Remove from history")
            onCopy: cast.copy(index)
            onDoPin: if (Stashed.keepText(text)) { Clipboards.remove(index); cast.kept() }
            onRemoveButton: Clipboards.remove(index)
        }
    }
    Item {
        id: bottomPart
        visible: cast.isOn
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Tokens.space3 }
        height: Tokens.sizeControl
        TextButton { anchors.left: parent.left; enabled: Clipboards.count > 0; backdrop: "transparent"; hintLabel: qsTr("Clear all"); onTapped: Clipboards.clear() }
        TextButton { anchors.right: parent.right; backdrop: "transparent"; hintLabel: qsTr("Turn off history"); onTapped: Settings.apply("clipboardHistory", false) }
    }
}
