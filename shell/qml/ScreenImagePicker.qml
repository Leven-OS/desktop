// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.taskmanager as TaskManager
import Design
import Shell.Core

// Screen share picker with live previews; nothing preselected
Column {
    id: selection
    property bool screens: true
    property bool windows: true
    property bool more: false
    // [{screen: name} or {window: uuid}]
    property var pickedOnes: []
    signal done()
    readonly property int column_count: Math.max(1, Math.min(3, Math.floor(width / 180)))
    readonly property int tabWidth: Math.floor((width - (column_count - 1) * Tokens.space2) / column_count)
    spacing: Tokens.space2
    function je(v) { return pickedOnes.some(z => z.screen === v.screen && z.window === v.window) }
    function toggle(v) { pickedOnes = je(v) ? pickedOnes.filter(z => z.screen !== v.screen || z.window !== v.window) : more ? pickedOnes.concat([v]) : [v] }

    component Card: PushButton {
        id: card
        property var vec: ({})
        property string label
        property var icon: ""
        width: selection.tabWidth; height: Math.round(width * 0.62) + 36
        chosen: selection.je(vec); backdrop: Tokens.is_active; hintLabel: label
        Accessible.role: selection.more ? Accessible.CheckBox : Accessible.RadioButton
        Accessible.checked: chosen
        // A second press on a selected card confirms
        onTapped: if (chosen && !selection.more) selection.done(); else selection.toggle(vec)
        Item {
            x: 6; y: 6; width: parent.width - 12; height: parent.height - 42
            // KWin has no preview of a minimized window, keep the icon
            Icon { visible: card.icon !== "" && !preview.done; anchors.centerIn: parent; extent: 48; sourceRef: card.icon }
            WindowPreview { id: preview; anchors.fill: parent; window: card.vec.window || ""; screen: card.vec.screen || "" }
        }
        Row {
            x: 10; anchors.bottom: parent.bottom; height: 36; spacing: Tokens.space2
            Icon { visible: card.icon !== ""; anchors.verticalCenter: parent.verticalCenter; extent: 16; sourceRef: card.icon }
            TextLabel { anchors.verticalCenter: parent.verticalCenter; width: card.width - 20 - (card.icon !== "" ? 16 + Tokens.space2 : 0); elide: Text.ElideRight; text: card.label }
        }
    }

    TextLabel { visible: selection.screens && selection.windows; styleName: "male"; color: Tokens.text2; text: qsTr("Whole screen") }
    Flow {
        visible: selection.screens
        width: parent.width; spacing: Tokens.space2
        Repeater {
            model: Application.screens.length
            delegate: Card {
                required property int index
                readonly property var s: Application.screens[index]
                vec: ({ screen: s ? s.name : "" })
                label: Application.screens.length < 2 ? qsTr("Everything on the screen") : (s && s.model ? s.model : qsTr("Screen %1").arg(index + 1))
            }
        }
    }
    Item { visible: selection.screens && selection.windows && list.count > 0; width: 1; height: Tokens.space1 }
    TextLabel { visible: selection.windows && list.count > 0; styleName: "male"; color: Tokens.text2; text: qsTr("One window") }
    Flow {
        visible: selection.windows
        width: parent.width; spacing: Tokens.space2
        Repeater {
            id: list
            model: TaskManager.TasksModel { groupMode: TaskManager.TasksModel.GroupDisabled; filterByScreen: false; filterByVirtualDesktop: false; filterByActivity: false }
            delegate: Card {
                required property var model
                visible: model.IsWindow === true
                vec: ({ window: String((model.WinIdList || [""])[0]) })
                label: model.display || ""
                icon: model.decoration || ""
            }
        }
    }
}
