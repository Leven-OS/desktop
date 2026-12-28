// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Shell.Core

// Desktop widgets, movable only in edit mode; position measured from the right edge
Item {
    id: overlay
    property bool edits: false
    property int below: 0
    property url wallpaper
    readonly property var dimensions: ({ clock: [352, 168], calendar: [352, 352], note: [352, 168] })
    readonly property int step: 8
    function add(kind) {
        const [w, h] = dimensions[kind]
        for (let r = 24; r + w < width; r += w + 16) for (let y = 24; y + h < height - below; y += step)
            if (!Icons.widgets.some(v => r < v.r + dimensions[v.kind][0] + 16 && r + w + 16 > v.r && y < v.y + dimensions[v.kind][1] + 16 && y + h + 16 > v.y)) { Icons.setWidgets(Icons.widgets.concat([{ kind: kind, r: r, y: y, text: "" }])); return true }
        return false
    }
    function alter(i, co) { Icons.setWidgets(Icons.widgets.map((v, k) => k === i ? Object.assign({}, v, co) : v)) }
    function remove(i) { Icons.setWidgets(Icons.widgets.filter((v, k) => k !== i)); if (!Icons.widgets.length) edits = false }
    readonly property date ted: Minutes.ted

    Repeater {
        // A count only, or editing note text recreates the widget and loses the cursor
        model: Icons.widgets.length
        delegate: Item {
            id: widget
            required property int index
            readonly property var v: Icons.widgets[index] || ({ kind: "clock", r: 0, y: 0, text: "" })
            width: overlay.dimensions[v.kind][0]; height: overlay.dimensions[v.kind][1]
            x: Math.max(0, overlay.width - v.r - width); y: Math.max(0, Math.min(v.y, overlay.height - overlay.below - height))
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
                Rectangle { anchors.fill: parent; radius: Tokens.radiusL; color: Tokens.overlay; border { width: overlay.edits ? 2 : 1; color: overlay.edits ? Tokens.accent : Tokens.edge } }
                Loader { anchors.fill: parent; enabled: !overlay.edits; sourceComponent: widget.v.kind === "calendar" ? calendar : widget.v.kind === "note" ? note : clock; property var data_: widget.v; property int order: widget.index }
                MouseArea {
                    visible: overlay.edits
                    anchors.fill: parent; cursorShape: Qt.SizeAllCursor
                    drag { target: body; threshold: 2 }
                    onReleased: {
                        const s = o => Math.round(o / overlay.step) * overlay.step
                        const r = Math.max(8, Math.min(overlay.width - widget.width - 8, s(widget.v.r - body.x))), y = Math.max(8, Math.min(overlay.height - overlay.below - widget.height, s(widget.v.y + body.y)))
                        body.x = 0; body.y = 0
                        overlay.alter(widget.index, { r: r, y: y })
                    }
                }
                IconButton { visible: overlay.edits; tooltip: false; anchors { right: parent.right; top: parent.top; margins: Tokens.space1 } character: "closeAction"; extent: 16; backdrop: Tokens.raised; hintLabel: qsTr("Remove widget"); onTapped: overlay.remove(widget.index) }
            }
        }
    }
    Component {
        id: clock
        Item {
            Column {
                anchors.centerIn: parent
                Text { anchors.horizontalCenter: parent.horizontalCenter; text: overlay.ted.toLocaleTimeString(Qt.locale(), Settings.clock12h ? "h:mm AP" : "H:mm"); color: Tokens.text; font { family: Tokens.strongFont; pixelSize: 72; weight: Tokens.weightClock; features: ({ "tnum": 1 }) } }
                TextLabel { anchors.horizontalCenter: parent.horizontalCenter; text: overlay.ted.toLocaleDateString(Qt.locale(), "dddd d. MMMM"); color: Tokens.text2 }
            }
        }
    }
    Component { id: calendar; Month { today: overlay.ted; loose: true; days: Reminders.days } }
    Component {
        id: note
        Flickable {
            id: popupWindow
            anchors { fill: parent; margins: Tokens.space4 }
            contentHeight: text.height; clip: true; boundsBehavior: Flickable.StopAtBounds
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
                Component.onDestruction: if (saveOption.running && data_ && data_.kind === "note") overlay.alter(order, { text: text.text })
                Timer { id: saveOption; interval: 600; onTriggered: if (data_.text !== text.text) overlay.alter(order, { text: text.text }) }
                TextLabel { visible: !text.text; text: qsTr("Write a note"); color: Tokens.text2 }
            }
        }
    }
    Rectangle {
        visible: overlay.edits
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: Tokens.space4 }
        width: series.width + 2 * Tokens.space3; height: 52; radius: Tokens.radiusL; color: Tokens.raised
        Row {
            id: series
            anchors.centerIn: parent; spacing: Tokens.space3
            TextLabel { anchors.verticalCenter: parent.verticalCenter; text: qsTr("Drag the widgets where you want them.") }
            PushButton { width: done.width + 2 * Tokens.space4; height: 36; main: true; hintLabel: qsTr("Done"); onTapped: overlay.edits = false; TextLabel { id: done; anchors.centerIn: parent; styleName: "emphasis"; text: qsTr("Done"); color: Tokens.fillText } }
        }
    }
}
