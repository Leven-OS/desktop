// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Shell.Core

// Desktop widgets sit on the icon grid, each over a block of cells, and are dragged like icons
Item {
    id: overlay
    required property int breadth
    required property int tallness
    property url wallpaper
    required property string screenName
    signal offer(int index, Item element, real x, real y)
    readonly property date ted: Minutes.ted
    // Block the dragged widget would land on
    property rect landing

    Rectangle {
        visible: overlay.landing.width > 0
        x: Tokens.space3 + overlay.landing.x * overlay.breadth + Tokens.space1; y: Tokens.space3 + overlay.landing.y * overlay.tallness + Tokens.space1
        width: overlay.landing.width * overlay.breadth - 2 * Tokens.space1; height: overlay.landing.height * overlay.tallness - 2 * Tokens.space1
        radius: Tokens.radiusL; color: Qt.alpha(Tokens.fill, 0.3); border { width: 1; color: Tokens.accent }
    }
    Repeater {
        // A count only, or editing note text recreates the widget and loses the cursor
        model: Icons.widgets.length
        delegate: Item {
            id: widget
            required property int index
            readonly property var v: Icons.widgets[index] || ({ kind: "clock", column: 0, line: 0, columns: 1, lines: 1, text: "", screen: "" })
            visible: v.screen === overlay.screenName
            readonly property bool writing: loader.item !== null && loader.item.writing === true
            readonly property point cell: Qt.point(Math.round((x + body.x - Tokens.space3 - Tokens.space1) / overlay.breadth), Math.round((y + body.y - Tokens.space3 - Tokens.space1) / overlay.tallness))
            x: Tokens.space3 + v.column * overlay.breadth + Tokens.space1; y: Tokens.space3 + v.line * overlay.tallness + Tokens.space1
            width: v.columns * overlay.breadth - 2 * Tokens.space1; height: v.lines * overlay.tallness - 2 * Tokens.space1
            z: drag.active ? 1 : 0
            Behavior on x { enabled: !Icons.placing && !Tokens.reduceMotion; NumberAnimation { duration: Tokens.durationMedium; easing.type: Easing.OutCubic } }
            Behavior on y { enabled: !Icons.placing && !Tokens.reduceMotion; NumberAnimation { duration: Tokens.durationMedium; easing.type: Easing.OutCubic } }
            onCellChanged: if (drag.active) overlay.landing = Icons.widgetPlace(index, cell.x, cell.y)
            Item {
                id: body
                width: parent.width; height: parent.height
                // KWin cannot blur under a widget in the wallpaper window, fake it with a scaled copy
                Cutout {
                    anchors.fill: parent
                    Image {
                        x: -widget.x - body.x; y: -widget.y - body.y; width: overlay.width; height: overlay.height
                        source: overlay.wallpaper; sourceSize.width: 64; fillMode: Image.PreserveAspectCrop; smooth: true; asynchronous: true
                    }
                }
                Rectangle { anchors.fill: parent; radius: Tokens.radiusL; color: Tokens.overlay; border { width: 1; color: Tokens.edge } }
                Loader { id: loader; anchors.fill: parent; sourceComponent: widget.v.kind === "calendar" ? calendar : widget.v.kind === "note" ? note : clock; property var data_: widget.v; property int order: widget.index }
                MouseArea {
                    anchors.fill: parent; acceptedButtons: Qt.RightButton
                    onClicked: u => overlay.offer(widget.index, this, u.x, u.y)
                }
                DragHandler {
                    id: drag
                    enabled: !widget.writing
                    acceptedButtons: Qt.LeftButton
                    grabPermissions: PointerHandler.CanTakeOverFromAnything
                    onActiveChanged: {
                        if (active) { overlay.landing = Icons.widgetPlace(widget.index, widget.cell.x, widget.cell.y); return }
                        // Copied as numbers, the point itself stays bound to the property
                        const column = widget.cell.x, line = widget.cell.y, i = widget.index
                        overlay.landing = Qt.rect(0, 0, 0, 0)
                        body.x = 0; body.y = 0
                        Icons.moveWidget(i, column, line)
                    }
                }
            }
        }
    }
    Component {
        id: clock
        Item {
            Column {
                anchors.centerIn: parent
                Text { anchors.horizontalCenter: parent.horizontalCenter; text: overlay.ted.toLocaleTimeString(Qt.locale(), "H:mm"); color: Tokens.text; font { family: Tokens.strongFont; pixelSize: 72; weight: Tokens.weightClock; features: ({ "tnum": 1 }) } }
                TextLabel { anchors.horizontalCenter: parent.horizontalCenter; text: overlay.ted.toLocaleDateString(Qt.locale(), qsTr("dddd, MMMM d")); color: Tokens.text2 }
            }
        }
    }
    Component { id: calendar; Item { clip: true; Month { y: Math.round((parent.height - height) / 2); width: parent.width; today: overlay.ted; loose: true; days: Reminders.days } } }
    Component {
        id: note
        Item {
            readonly property bool writing: text.activeFocus
            Flickable {
                id: popupWindow
                anchors { fill: parent; margins: Tokens.space4 }
                contentHeight: text.height; clip: true; boundsBehavior: Flickable.StopAtBounds; interactive: parent.writing
                TextEdit {
                    id: text
                    width: popupWindow.width; height: Math.max(popupWindow.height, contentHeight)
                    Component.onCompleted: text.text = data_.text
                    wrapMode: TextEdit.Wrap; textFormat: TextEdit.PlainText; selectByMouse: true
                    color: Tokens.text; selectionColor: Tokens.fill; selectedTextColor: Tokens.fillText
                    font { family: Tokens.fontFamily; pixelSize: Tokens.fontText; weight: Tokens.weightText }
                    Accessible.name: qsTr("Note")
                    onTextChanged: saveOption.restart()
                    onCursorRectangleChanged: { const r = cursorRectangle; if (r.y + r.height > popupWindow.contentY + popupWindow.height) popupWindow.contentY = r.y + r.height - popupWindow.height; else if (r.y < popupWindow.contentY) popupWindow.contentY = r.y }
                    Component.onDestruction: if (saveOption.running && data_ && data_.kind === "note") Icons.setNote(order, text.text)
                    Timer { id: saveOption; interval: 600; onTriggered: Icons.setNote(order, text.text) }
                    TextLabel { visible: !text.text; text: qsTr("Write a note"); color: Tokens.text2 }
                }
            }
            // The first click starts writing, until then the note drags like the others
            MouseArea {
                anchors.fill: parent
                visible: !parent.writing
                onClicked: u => { const p = mapToItem(text, u.x, u.y); text.forceActiveFocus(); text.cursorPosition = text.positionAt(p.x, p.y) }
            }
        }
    }
}
