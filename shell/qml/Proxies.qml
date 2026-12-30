// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Effects
import Design
import Design.Core
import Shell.Core

FocusScope {
    id: area
    property var chosen: []
    property string beingEdited
    property string messageText
    readonly property int breadth: 104
    readonly property int tallness: 108
    // Bottom strip taken by the panel including the gap
    property int below: 0
    property url wallpaper
    // Name of the screen this desktop covers, it shows only its own icons
    required property string screenName
    readonly property int column_count: Math.max(1, Math.floor((width - 2 * Tokens.space3) / breadth))
    readonly property int line_count: Math.max(1, Math.floor((height - below - 2 * Tokens.space3) / tallness))
    onColumn_countChanged: Icons.setGrid(column_count, line_count, screenName)
    onLine_countChanged: Icons.setGrid(column_count, line_count, screenName)
    Component.onCompleted: Icons.setGrid(column_count, line_count, screenName)
    Component.onDestruction: Icons.dropGrid(screenName)
    Connections { target: Icons; function onSelectionTaken(screen) { if (screen !== area.screenName) { area.chosen = []; area.beingEdited = "" } } }
    // Icons of this desktop only
    function ownIcons() { const v = []; for (let i = 0; i < icons.count; ++i) { const p = icons.itemAt(i); if (p && p.here) v.push(p) } return v }
    Connections { target: Icons; function onError(v) { area.messageText = v; hideWindow.restart() } }
    Timer { id: hideWindow; interval: 6000; onTriggered: area.messageText = "" }
    onActiveFocusChanged: if (!activeFocus) beingEdited = ""

    function selection(file, addButton) {
        if (!addButton) chosen = [file]
        else chosen = chosen.includes(file) ? chosen.filter(s => s !== file) : chosen.concat([file])
    }
    function rename(file) { chosen = [file]; beingEdited = file }
    // Only this item takes keys, or Delete in a note could delete icons
    Item {
        id: keyCaps
        focus: true
        Keys.onPressed: u => {
            const one = area.chosen.length === 1
            if (u.key === Qt.Key_Delete) Icons.toTrash(area.chosen)
            else if (u.key === Qt.Key_F2 && one) area.rename(area.chosen[0])
            else if (u.key === Qt.Key_Return || u.key === Qt.Key_Enter) Icons.open_up(area.chosen)
            else if (u.key === Qt.Key_Escape) area.chosen = []
            else if (u.matches(StandardKey.SelectAll)) area.chosen = area.ownIcons().map(p => p.file)
            else if (u.matches(StandardKey.Copy)) Icons.copy(area.chosen, false)
            else if (u.matches(StandardKey.Cut)) Icons.copy(area.chosen, true)
            else if (u.matches(StandardKey.Paste)) Icons.insert(area.screenName)
            else if ([Qt.Key_Left, Qt.Key_Right, Qt.Key_Up, Qt.Key_Down].includes(u.key)) area.arrow(u.key)
            else return
            u.accepted = true
        }
    }
    function arrow(k) {
        let z = null, best = null, further = 1e9
        const own = ownIcons()
        for (const p of own) if (p.file === chosen[chosen.length - 1]) z = p
        for (const p of own) {
            const dx = z ? p.column - z.column : p.column + 1, dy = z ? p.line - z.line : p.line
            const forward = !z ? 1 : k === Qt.Key_Left ? -dx : k === Qt.Key_Right ? dx : k === Qt.Key_Up ? -dy : dy
            const asidePath = !z ? dx + dy : Math.abs(k === Qt.Key_Left || k === Qt.Key_Right ? dy : dx)
            if (p !== z && forward > 0 && forward + asidePath * 3 < further) { further = forward + asidePath * 3; best = p }
        }
        if (best) chosen = [best.file]
    }

    MouseArea {
        id: background_mode
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        property point beginning
        property var drive: []
        onPressed: u => {
            keyCaps.forceActiveFocus(); area.beingEdited = ""; Icons.takeSelection(area.screenName)
            beginning = Qt.point(u.x, u.y); drive = u.modifiers & Qt.ControlModifier ? area.chosen : []
            if (u.button === Qt.LeftButton) { area.chosen = drive; decoration.width = decoration.height = 0 }
        }
        onPositionChanged: u => {
            if (!(pressedButtons & Qt.LeftButton)) return
            decoration.x = Math.min(u.x, beginning.x); decoration.y = Math.min(u.y, beginning.y); decoration.width = Math.abs(u.x - beginning.x); decoration.height = Math.abs(u.y - beginning.y)
            const v = drive.slice()
            for (const p of area.ownIcons()) { if (p.x < decoration.x + decoration.width && p.x + p.width > decoration.x && p.y < decoration.y + decoration.height && p.y + p.height > decoration.y && !v.includes(p.file)) v.push(p.file) }
            area.chosen = v
        }
        onReleased: decoration.width = decoration.height = 0
        onClicked: u => { if (Computer.opened === "sidebar") Computer.closeUp(); if (u.button === Qt.RightButton) { area.chosen = []; menu.entries = area.desktopOffer(); menu.reveal(background_mode, u.x, u.y, "") } }
    }
    // Folder or program under the dragged things
    property string dropTarget
    function iconAt(x, y) {
        const c = Math.floor((x - Tokens.space3) / breadth), l = Math.floor((y - Tokens.space3) / tallness)
        for (const p of ownIcons()) if (p.column === c && p.line === l) return p
        return null
    }
    // Press point, origin cell and file names of our own dragged icons
    function ownDrag(d) { return d.formats.includes(area.ownFormat) ? JSON.parse(d.getDataAsString(area.ownFormat)) : null }
    function targetOf(d) {
        const p = iconAt(d.x, d.y), own = ownDrag(d)
        return p && !(own && own.files.includes(p.file)) && Icons.takes(p.file) ? p.file : ""
    }
    readonly property string ownFormat: "application/x-leven-desktop"
    readonly property string programFormat: "application/x-leven-app"
    // Cell a dragged widget points at, given the press point inside it
    function widgetAt(d) {
        const w = JSON.parse(d.getDataAsString(widgets.format))
        return { index: w.index, column: Math.round((d.x - w.x - Tokens.space3 - Tokens.space1) / breadth), line: Math.round((d.y - w.y - Tokens.space3 - Tokens.space1) / tallness) }
    }
    DropArea {
        anchors.fill: parent
        onPositionChanged: d => {
            area.dropTarget = d.hasUrls ? area.targetOf(d) : ""
            if (!d.formats.includes(widgets.format)) return
            const w = area.widgetAt(d)
            widgets.landing = Icons.widgetPlace(w.index, w.column, w.line, area.screenName)
        }
        onExited: { area.dropTarget = ""; widgets.landing = Qt.rect(0, 0, 0, 0) }
        onDropped: d => {
            area.dropTarget = ""
            widgets.landing = Qt.rect(0, 0, 0, 0)
            if (d.formats.includes(widgets.format)) {
                const w = area.widgetAt(d)
                Icons.moveWidget(w.index, w.column, w.line, area.screenName)
                d.accept(Qt.CopyAction)
                return
            }
            const program = d.formats.includes(area.programFormat)
            if (!d.hasUrls && !program) return
            const target = d.hasUrls ? area.targetOf(d) : "", mayMove = (d.supportedActions & Qt.MoveAction) !== 0
            const column = Math.max(0, Math.min(area.column_count - 1, Math.floor((d.x - Tokens.space3) / area.breadth)))
            const line = Math.max(0, Math.min(area.line_count - 1, Math.floor((d.y - Tokens.space3) / area.tallness)))
            if (target) Icons.dropOnto(d.urls, target, mayMove)
            else if (d.formats.includes(area.ownFormat)) {
                // Our icons only change cells, possibly on another screen
                const own = area.ownDrag(d)
                Icons.takeSelection(area.screenName)
                area.chosen = own.files
                Icons.relocate(own.files, Math.round((d.x - own.x - Tokens.space3) / area.breadth) - own.column, Math.round((d.y - own.y - Tokens.space3) / area.tallness) - own.line, area.screenName)
            } else if (program) Icons.addShortcut(d.getDataAsString(area.programFormat), column, line, area.screenName)
            else Icons.dropped(d.urls, mayMove, column, line, area.screenName)
            // Never report a move, or the other program could delete the file
            d.accept(Qt.CopyAction)
        }
    }
    function desktopOffer() {
        return [
            { text: qsTr("New folder"), action: () => { const n = Icons.newFolder(area.screenName); if (n) area.rename(n) } },
            { text: qsTr("Paste"), hotkey: "Ctrl+V", is_off: !Icons.clipboardHasFiles(), action: () => Icons.insert(area.screenName) },
            { text: qsTr("Arrange icons"), is_off: icons.count === 0, action: () => Icons.arrangeIcons() },
            { text: qsTr("Open the Desktop folder"), action: () => Icons.showFolder() },
            { text: qsTr("Add widget: Clock"), separated: true, action: () => area.addWidget("clock") },
            { text: qsTr("Add widget: Calendar"), action: () => area.addWidget("calendar") },
            { text: qsTr("Add widget: Note"), action: () => area.addWidget("note") },
            { text: qsTr("Change wallpaper"), separated: true, action: () => Computer.openSettings("design") },
            { text: qsTr("Display settings"), action: () => Computer.openSettings("screen") }
        ]
    }
    function addWidget(kind) {
        if (Icons.addWidget(kind, area.screenName)) return
        messageText = qsTr("There is no room for the widget. Make space on the desktop first.")
        hideWindow.restart()
    }
    function iconOffer() {
        const v = chosen, one = v.length === 1
        return [
            { text: qsTr("Open"), hotkey: "Enter", action: () => Icons.open_up(v) },
            { text: qsTr("Cut"), hotkey: "Ctrl+X", separated: true, action: () => Icons.copy(v, true) },
            { text: qsTr("Copy"), hotkey: "Ctrl+C", action: () => Icons.copy(v, false) },
            { text: qsTr("Put on the Shelf"), action: () => Stashed.addFiles(v.map(s => Icons.address(s))) },
            { text: qsTr("Rename"), hotkey: "F2", is_off: !one, separated: true, action: () => area.rename(v[0]) },
            { text: qsTr("Move to trash"), hotkey: "Delete", action: () => Icons.toTrash(v) }
        ]
    }

    Repeater {
        id: icons
        model: Icons
        delegate: Item {
            id: icon_
            required property string file
            required property string label
            required property string icon
            required property url address
            required property url picture
            required property int column
            required property int line
            required property string screen
            readonly property bool here: screen === area.screenName
            visible: here
            readonly property bool chosenItem: area.chosen.includes(file)
            readonly property bool isEditing: area.beingEdited === file
            x: Tokens.space3 + column * area.breadth; y: Tokens.space3 + line * area.tallness
            width: area.breadth; height: area.tallness; z: isEditing ? 2 : 1
            Behavior on x { enabled: icon_.here && !Icons.placing && !Tokens.reduceMotion; NumberAnimation { duration: Tokens.durationMedium; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve } }
            Behavior on y { enabled: icon_.here && !Icons.placing && !Tokens.reduceMotion; NumberAnimation { duration: Tokens.durationMedium; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve } }
            Accessible.role: Accessible.ListItem
            Accessible.name: label
            Accessible.selected: chosenItem
            Item {
                id: body
                width: parent.width; height: parent.height
                Rectangle {
                    anchors { fill: parent; margins: 3 }
                    radius: Tokens.radiusM
                    color: icon_.chosenItem || area.dropTarget === icon_.file ? Qt.alpha(Tokens.fill, 0.55) : mouse.containsMouse ? Qt.alpha(Tokens.shadow, 0.25) : "transparent"
                    border { width: icon_.chosenItem || area.dropTarget === icon_.file ? 1 : 0; color: Tokens.accent }
                }
                Image { id: preview; anchors.horizontalCenter: parent.horizontalCenter; y: 12; width: 64; height: 48; source: icon_.picture; sourceSize { width: 128; height: 128 } fillMode: Image.PreserveAspectFit; asynchronous: true; autoTransform: true }
                Icon { visible: preview.status !== Image.Ready; anchors.horizontalCenter: parent.horizontalCenter; y: 12; extent: 48; sourceRef: icon_.icon }
                Text {
                    id: description
                    visible: !icon_.isEditing
                    anchors { top: parent.top; topMargin: 64; horizontalCenter: parent.horizontalCenter }
                    width: parent.width - 12; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight; textFormat: Text.PlainText
                    text: icon_.label; color: Tokens.fillText; font { family: Tokens.fontFamily; pixelSize: Tokens.fontSmall; weight: Tokens.weightStrong }
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowColor: Tokens.shadow; shadowBlur: 0.35; shadowOpacity: 1; shadowVerticalOffset: 1; shadowScale: 1.02 }
                }
            }
            MouseArea {
                id: mouse
                anchors.fill: parent
                enabled: !icon_.isEditing
                hoverEnabled: true; acceptedButtons: Qt.LeftButton | Qt.RightButton
                onPressed: u => {
                    keyCaps.forceActiveFocus(); area.beingEdited = ""; Icons.takeSelection(area.screenName)
                    if (u.button === Qt.RightButton ? !icon_.chosenItem : !icon_.chosenItem || u.modifiers & Qt.ControlModifier) area.selection(icon_.file, u.modifiers & Qt.ControlModifier)
                }
                onClicked: u => {
                    if (u.button === Qt.RightButton) { menu.entries = area.iconOffer(); menu.reveal(mouse, u.x, u.y, icon_.file) }
                    else if (!(u.modifiers & Qt.ControlModifier)) { area.selection(icon_.file, false); if (Application.styleHints.singleClickActivation && !(u.modifiers & Qt.ShiftModifier)) Icons.open_up([icon_.file]) }
                }
                onDoubleClicked: u => { if (u.button === Qt.LeftButton && !Application.styleHints.singleClickActivation) Icons.open_up([icon_.file]) }
                DragSource {
                    grip: mouse
                    picture: body
                    actions: Qt.CopyAction | Qt.MoveAction
                    mimeData: at => {
                        const m = { "text/uri-list": area.chosen.map(s => Icons.address(s).toString()).join("\r\n") }
                        m[area.ownFormat] = JSON.stringify({ x: Math.round(at.x), y: Math.round(at.y), column: icon_.column, line: icon_.line, files: area.chosen })
                        return m
                    }
                }
            }
            Field {
                visible: icon_.isEditing
                y: 62; width: parent.width; height: 32; color: Tokens.raised
                input.anchors.leftMargin: 6; input.anchors.rightMargin: 6
                onVisibleChanged: if (visible) { text = icon_.file; takeFocus(); const t = text.lastIndexOf("."); input.select(0, t > 0 ? t : text.length) }
                // Renaming reloads the list and destroys this item, so keep own references
                onConfirmed: t => { const p = area, s = hideWindow, k = keyCaps, v = Icons.rename(icon_.file, t); if (v) { p.messageText = v; s.restart() } else { p.beingEdited = ""; k.forceActiveFocus() } }
                onCancelled: { area.beingEdited = ""; keyCaps.forceActiveFocus() }
            }
        }
    }
    Widgets {
        id: widgets
        anchors.fill: parent; z: 2
        breadth: area.breadth; tallness: area.tallness; wallpaper: area.wallpaper; screenName: area.screenName
        onOffer: (index, element, x, y) => { menu.entries = [{ text: qsTr("Remove widget"), action: () => Icons.removeWidget(index) }]; menu.reveal(element, x, y, "") }
    }
    Rectangle { id: decoration; visible: width > 2 || height > 2; color: Qt.alpha(Tokens.fill, 0.3); border { width: 1; color: Tokens.accent } radius: 2; z: 3 }
    Rectangle {
        visible: area.messageText !== "" && Icons.mainScreen === area.screenName
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: area.below + Tokens.space4 }
        width: sentence.width + 2 * Tokens.space4; height: 40; radius: Tokens.radiusM; color: Tokens.raised; z: 4
        TextLabel { id: sentence; anchors.centerIn: parent; text: area.messageText }
    }
    PopupMenu { id: menu; z: 5; breadth: 260; bottomInset: area.below }
}
