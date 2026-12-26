// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Shell.Core

// Portal prompt from a program; only buttons and Esc dismiss it
Window {
    id: window
    readonly property var o: ProgramQuestions.ted
    readonly property bool selection: o.app !== undefined
    readonly property bool image: o.image === true
    property string picked
    property bool allItems: false
    // Someone who is typing must not confirm by accident
    property bool ready: false
    function freshOne() {
        // Read from data, the selection is recalculated only after this
        const menu = o.app
        ready = false; delay.restart(); allItems = menu !== undefined && !menu.length
        const a = menu ? menu.find(x => x.id === o.latest) || menu[0] : null
        picked = a ? a.id : ""
        keyHandler.forceActiveFocus()
    }
    function respond(yes) { if (!yes || ready) ProgramQuestions.respond(yes, image ? (sources.item && sources.item.pickedOnes.length ? JSON.stringify(sources.item.pickedOnes) : "") : picked) }
    onOChanged: if (visible && (o.app !== undefined || o.headline !== undefined || o.image !== undefined)) freshOne()
    color: "transparent"
    title: sheetColor.headline
    Component.onCompleted: { Frame.enqueue(window, Frame.OverlayLayer); Frame.onActivation(window); visible = true; freshOne() }
    Timer { id: delay; interval: 700; onTriggered: window.ready = true }

    QuestionSheet {
        id: sheetColor
        anchors.fill: parent
        opacity: 0
        NumberAnimation on opacity { to: 1; duration: Tokens.durationMedium }
        breadth: window.image ? 660 : 460
        headline: window.image ? qsTr("What do you want to share?") : window.selection ? qsTr("Open with") : window.o.headline || ""
        text: window.image ? qsTr("%1 will see it until you stop sharing.").arg(window.o.who) : window.selection ? window.o.file || "" : window.o.text || ""
        Item {
            id: keyHandler
            width: 1; height: 1; focus: true
            Keys.onEscapePressed: window.respond(false)
            Keys.onReturnPressed: if (window.selection || window.image) window.respond(true)
            Keys.onDownPressed: offset(1)
            Keys.onUpPressed: offset(-1)
            function offset(k) {
                if (!window.selection || !list.entries.length) return
                const i = Math.max(0, Math.min(list.entries.length - 1, list.entries.findIndex(a => a.id === window.picked) + k))
                window.picked = list.entries[i].id; list.positionViewAtIndex(i, ListView.Contain)
            }
        }
        Icon { visible: !window.selection && !window.image && sourceRef !== ""; x: Tokens.space5; extent: 48; sourceRef: window.o.icon || "" }
        Loader {
            id: sources
            active: window.image; x: Tokens.space5; width: parent.width - 2 * x
            source: "ScreenImagePicker.qml"
            onLoaded: { item.width = Qt.binding(() => sources.width); item.screens = window.o.screens; item.windows = window.o.windows; item.more = window.o.more }
            Connections { target: sources.item; function onDone() { window.respond(true) } }
        }
        ListView {
            id: list
            readonly property var entries: !window.selection ? [] : window.allItems ? window.o.app.concat(window.o.following) : window.o.app
            visible: window.selection
            x: Tokens.space3; width: parent.width - 2 * x; height: Math.min(contentHeight, 320)
            clip: true; boundsBehavior: Flickable.StopAtBounds
            model: entries.length
            Accessible.role: Accessible.List
            delegate: PushButton {
                id: line
                required property int index
                readonly property var a: list.entries[index] ?? ({ id: "", label: "", icon: "" })
                width: ListView.view.width; height: Tokens.sizeMenuRow
                activeFocusOnTab: false; chosen: window.picked === a.id; hintLabel: a.label
                Accessible.role: Accessible.RadioButton
                Accessible.checked: chosen
                onTapped: { if (window.picked === a.id) window.respond(true); window.picked = a.id }
                Icon { x: 10; anchors.verticalCenter: parent.verticalCenter; extent: Tokens.iconRow; sourceRef: line.a.icon }
                TextLabel { x: 46; anchors.verticalCenter: parent.verticalCenter; width: parent.width - x - 10; elide: Text.ElideRight; text: line.a.label }
            }
        }
        TextButton { visible: window.selection && !window.allItems && window.o.following.length > 0; x: Tokens.space5 - Tokens.space4; backdrop: "transparent"; text: qsTr("More apps"); onTapped: { window.allItems = true; keyHandler.forceActiveFocus() } }
        buttonList: [
            TextButton { text: window.o.ne || (window.selection || window.image ? qsTr("Cancel") : qsTr("Don't allow")); onTapped: window.respond(false) },
            TextButton { main: true; enabled: window.image ? !!sources.item && sources.item.pickedOnes.length > 0 : !window.selection || window.picked !== ""; text: window.o.yes || (window.image ? qsTr("Share") : window.selection ? qsTr("Open") : qsTr("Allow")); onTapped: window.respond(true) }
        ]
    }
}
