// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import Shell.Core

// Menu of the Layout button in the window title bar
Window {
    id: window
    property var goal: null
    color: "transparent"
    visible: false
    Component.onCompleted: Frame.enqueue(window, Frame.OverlayLayer)
    TilingData { id: hyphenation }
    Connections {
        target: Computer
        function onTilingPrepared(description) {
            if (window.visible) { window.closeUp(); return }
            const c = JSON.parse(description), s = Application.screens.find(o => o.name === c.screen)
            if (s) window.screen = s
            window.goal = c
            window.visible = true
            appear.restart()
            card.forceActiveFocus()
            window.blur()
        }
    }
    function blur() { Glass.blur(window, goal ? Qt.rect(card.x, card.y, card.width, card.height) : Qt.rect(0, 0, 0, 0), Tokens.radiusL, false) }
    function closeUp() { goal = null; visible = false }
    function proved(action) { const id = goal.id; closeUp(); action(id) }
    onWidthChanged: Qt.callLater(blur)
    onActiveChanged: if (!active && visible) closeUp()

    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: window.closeUp() }
    Appear { id: appear; item: card; shift: slide }
    Area {
        id: card
        transform: Translate { id: slide }
        onHeightChanged: Qt.callLater(window.blur)
        onXChanged: Qt.callLater(window.blur)
        onYChanged: Qt.callLater(window.blur)
        width: 284; height: column.height + 2 * Tokens.space3
        x: window.goal ? Math.max(8, Math.min(window.width - width - 8, window.goal.x + window.goal.breadth - width - 4)) : 0
        y: window.goal ? Math.max(8, Math.min(window.height - height - 8, window.goal.y + Tokens.sizeTitleBar + 2)) : 0
        Keys.onEscapePressed: window.closeUp()
        Keys.onRightPressed: further(true)
        Keys.onDownPressed: further(true)
        Keys.onLeftPressed: further(false)
        Keys.onUpPressed: further(false)
        function further(forward) { const p = (window.activeFocusItem || card).nextItemInFocusChain(forward); if (p) p.forceActiveFocus() }
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }
        Column {
            id: column
            x: Tokens.space3; y: Tokens.space3; width: parent.width - 2 * Tokens.space3
            Grid {
                columns: 3; spacing: Tokens.space3; bottomPadding: Tokens.space2
                Repeater {
                    model: hyphenation.list
                    delegate: Item {
                        id: grid
                        required property int index
                        required property var modelData
                        width: (column.width - 2 * Tokens.space3) / 3; height: 50
                        Repeater {
                            model: grid.modelData
                            delegate: PushButton {
                                id: cast
                                required property int index
                                required property var modelData
                                x: Math.round(modelData[0] * grid.width) + 1; y: Math.round(modelData[1] * grid.height) + 1
                                width: Math.round((modelData[0] + modelData[2]) * grid.width) - x - 1; height: Math.round((modelData[1] + modelData[3]) * grid.height) - y - 1
                                corner: Math.min(3, Tokens.radiusXs)
                                backdrop: Tokens.button
                                main: overChosen
                                hintLabel: modelData[4]
                                onTapped: window.proved(id => Windows.place(id, grid.index, cast.index))
                            }
                        }
                    }
                }
            }
            Line { hintLabel: qsTr("Hide to panel"); onTapped: window.proved(id => Windows.hideWindow(id)) }
            Line { visible: window.goal !== null && window.goal.fixed; hintLabel: qsTr("Free window"); onTapped: window.proved(id => Windows.release(id)) }
        }
    }
    component Line: PushButton {
        id: line
        width: column.width; height: 34
        TextLabel { x: 8; anchors.verticalCenter: parent.verticalCenter; text: line.hintLabel }
    }
}
