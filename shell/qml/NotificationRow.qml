// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design

Item {
    id: line
    required property var m
    required property var list
    required property int order
    readonly property var kde: list.index(order, 0)
    readonly property bool work: m.type === 2
    required property var management
    // Confirm inside the notification before muting
    property bool asking: false
    signal opened()
    property bool card: false
    readonly property int kraj: card ? Tokens.space3 : 0
    height: column.height + 2 * Tokens.space3 + (card ? Tokens.space2 : 0)
    HoverHandler { id: above }
    readonly property bool pointerAbove: above.hovered

    Rectangle { visible: line.card; x: line.kraj; width: parent.width - 2 * x; height: parent.height - Tokens.space2; radius: Tokens.radiusM; color: Tokens.card }
    MouseArea { anchors.fill: parent; onClicked: { if (line.m.hasDefaultAction) line.list.invokeDefaultAction(line.kde); line.opened() } }
    Item {
        id: icon
        x: line.kraj + Tokens.space4; y: Tokens.space3; width: 32; height: 32
        Icon { anchors.fill: parent; extent: 32; sourceRef: line.m.image || line.m.iconName || line.m.applicationIconName || "preferences-desktop-notification" }
    }
    Column {
        id: column
        anchors { left: icon.right; leftMargin: Tokens.space3; right: parent.right; rightMargin: line.kraj + Tokens.space4 }
        y: Tokens.space3; spacing: 2
        Item {
            width: parent.width; height: label.height
            TextLabel { id: label; styleName: "emphasis"; text: line.m.summary || line.m.applicationName || ""; anchors { left: parent.left; right: silenceButton.visible ? silenceButton.left : time.left; rightMargin: Tokens.space2 } elide: Text.ElideRight }
            TextLabel {
                id: time; styleName: "male"; anchors.right: parent.right; visible: !closeAction.visible
                text: Qt.formatTime(line.m.updated && !isNaN(line.m.updated) ? line.m.updated : line.m.created, "H:mm")
            }
            IconButton {
                id: silenceButton
                visible: closeAction.visible && !!line.m.desktopEntry && !line.asking
                tooltip: false; width: 24; height: 24; extent: 14; anchors { right: closeAction.left; verticalCenter: parent.verticalCenter }
                character: "noBell"; hintLabel: qsTr("Turn off notifications from this app")
                onTapped: line.asking = true
            }
            IconButton {
                id: closeAction
                visible: (above.hovered || activeFocus) && line.m.closable !== false
                tooltip: false; width: 24; height: 24; extent: 14; anchors { right: parent.right; rightMargin: -4; verticalCenter: parent.verticalCenter }
                character: "closeAction"; hintLabel: qsTr("Remove notification")
                onTapped: line.list.close(line.kde)
            }
        }
        TextLabel { visible: text !== "" && line.m.applicationName !== label.text; styleName: "male"; text: line.m.applicationName || ""; width: parent.width; elide: Text.ElideRight }
        TextLabel {
            visible: text !== ""; width: parent.width
            text: line.m.body || ""; textFormat: Text.StyledText; wrapMode: Text.Wrap; maximumLineCount: 4; elide: Text.ElideRight
            linkColor: Tokens.accent; color: Tokens.text2
            onLinkActivated: l => { if (/^https?:/.test(l)) Qt.openUrlExternally(l) }
        }
        Rectangle {
            visible: line.work && line.m.percentage > 0
            width: parent.width; height: 4; radius: 2; color: Tokens.lowered
            Rectangle { width: parent.width * (line.m.percentage || 0) / 100; height: 4; radius: 2; color: Tokens.accent }
        }
        TextLabel { visible: line.asking; topPadding: Tokens.space2; width: parent.width; wrapMode: Text.WordWrap; text: qsTr("Turn off all notifications from %1? You can allow them again in Settings.").arg(line.m.applicationName || label.text) }
        Row {
            visible: line.asking
            topPadding: Tokens.space1; spacing: Tokens.space2
            TextButton { text: qsTr("Turn off"); onTapped: line.management.silence(line.m.desktopEntry) }
            TextButton { text: qsTr("Keep"); onTapped: line.asking = false }
        }
        Item { width: 1; height: Tokens.space1; visible: action.visible }
        Flow {
            id: action
            visible: actionListing.count > 0 && !line.asking
            width: parent.width; spacing: Tokens.space2
            Repeater {
                id: actionListing
                model: line.m.actionNames ? line.m.actionNames.length : 0
                delegate: PushButton {
                    required property int index
                    width: Math.min(description.implicitWidth + 2 * Tokens.space3, action.width); height: 32
                    backdrop: Tokens.is_active
                    hintLabel: line.m.actionLabels[index] || ""
                    onTapped: { line.list.invokeAction(line.kde, line.m.actionNames[index]); line.opened() }
                    TextLabel { id: description; anchors.centerIn: parent; text: parent.parent.hintLabel; width: Math.min(implicitWidth, action.width - 2 * Tokens.space3); elide: Text.ElideRight }
                }
            }
        }
    }
}
