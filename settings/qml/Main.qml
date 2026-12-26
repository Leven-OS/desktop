// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

AppWindow {
    id: window
    title: qsTr("Settings")
    defaults: Qt.size(1200, 760)
    minimumWidth: 760; minimumHeight: 420
    sidebar: Tokens.sizeSidebarSettings
    visible: true
    property int openedCards: 0
    property string page: "overview"
    // Left bar section: id, name, icon, pages; first is main, siblings tabs, children have back
    readonly property var partitions: textLookup.partitions
    readonly property var partition: partitions.find(o => o.pages.some(p => p[0] === page)) ?? partitions[0]
    readonly property bool subpage: partition.subordinate === true && page !== partition.pages[0][0]
    readonly property var neighbors: partition.subordinate || partition.pages.length < 2 ? [] : partition.pages
    readonly property string pageHeading: subpage ? pageTitle(page) : partition.label
    readonly property var order: partitions.reduce((v, o) => v.concat(o.pages.map(p => p[0])), [])
    function back() { page = partition.pages[0][0] }
    function pageTitle(id) { for (const o of partitions) for (const p of o.pages) if (p[0] === id) return p[1]; return "" }
    // "sound" opens a page, "sound/Loudness" also highlights that item on it
    function go_over() {
        const [destination, ...co] = Connection.page.split("/")
        if (order.includes(destination)) find({ page: destination, label: co.join("/") || pageTitle(destination) })
    }
    function find(co) {
        if (!co) return
        page = co.page
        searching.text = ""
        contents.forceActiveFocus()
        if (co.label !== pageTitle(co.page)) Qt.callLater(() => { if (contents.item) contents.item.find(co.label) })
    }
    Component.onCompleted: go_over()
    Connections { target: Connection; function onPageChanged() { window.go_over() } }
    onActiveFocusItemChanged: Qt.callLater(revealFocused)
    function revealFocused() { if (activeFocusItem && contents.item) contents.item.reveal(activeFocusItem) }
    Shortcut { sequences: [StandardKey.Find]; enabled: window.openedCards === 0; onActivated: { searching.takeFocus(); searching.input.selectAll() } }
    Shortcut { sequences: [StandardKey.Close, StandardKey.Quit]; onActivated: window.close() }

    TextLookup { id: textLookup }

    Item {
        id: sidebar
        width: window.sidebar; height: parent.height
        enabled: window.openedCards === 0
        readonly property var results: searching.text.trim() ? textLookup.find(searching.text) : []
        PushButton {
            id: ja
            x: Tokens.space2; width: parent.width - 2 * x; height: 56
            hintLabel: qsTr("My account")
            onTapped: { searching.text = ""; window.page = "account" }
            Avatar { id: tvar; x: 6; anchors.verticalCenter: parent.verticalCenter; extent: 44; picture: Accounts.ja.picture ?? ""; name: name.text }
            Column {
                anchors { left: tvar.right; leftMargin: Tokens.space3; right: parent.right; rightMargin: Tokens.space2; verticalCenter: parent.verticalCenter }
                TextLabel { id: name; width: parent.width; styleName: "emphasis"; font.family: Tokens.strongFont; text: Accounts.ja.name || Connection.name; elide: Text.ElideRight }
                TextLabel { width: parent.width; styleName: "male"; color: Tokens.text; opacity: 0.85; text: qsTr("My account"); elide: Text.ElideRight }
            }
        }
        Field {
            id: searching
            anchors { top: ja.bottom; topMargin: Tokens.space3 }
            x: Tokens.space2; width: parent.width - 2 * x; height: 40
            character: "searchField"; hint: qsTr("What do you want to set?")
            onConfirmed: window.find(sidebar.results[Math.max(0, found.chosenOne)])
            onCancelled: text = ""
            onTextChanged: found.chosenOne = 0
            input.Keys.onDownPressed: found.chosenOne = Math.min(sidebar.results.length - 1, found.chosenOne + 1)
            input.Keys.onUpPressed: found.chosenOne = Math.max(0, found.chosenOne - 1)
        }
        Flickable {
            id: scrolling
            anchors { left: parent.left; right: parent.right; top: searching.bottom; topMargin: Tokens.space4; bottom: parent.bottom; bottomMargin: Tokens.space2 }
            contentHeight: searching.text.trim() ? found.height : list.height
            onContentHeightChanged: contentY = 0
            boundsBehavior: Flickable.StopAtBounds; clip: true
            function reveal(element) {
                const y = element.mapToItem(contentItem, 0, 0).y
                if (y < contentY) contentY = y; else if (y + element.height > contentY + height) contentY = y + element.height - height
            }
            Column {
                id: list
                visible: !searching.text.trim()
                width: parent.width
                Repeater {
                    model: window.partitions
                    delegate: SidebarEntry {
                        id: entry
                        required property var modelData
                        chosen: window.partition.id === modelData.id
                        character: modelData.character; text: modelData.label
                        onChosenChanged: if (chosen) Qt.callLater(scrolling.reveal, entry)
                        onActiveFocusChanged: if (activeFocus) scrolling.reveal(entry)
                        onTapped: { window.page = modelData.pages[0][0]; if (contents.item) contents.item.cast = "" }
                    }
                }
            }
            Column {
                id: found
                property int chosenOne: 0
                visible: searching.text.trim() !== ""
                x: Tokens.space2; width: parent.width - 2 * x; spacing: 2
                Repeater {
                    model: sidebar.results
                    delegate: PushButton {
                        id: found_match
                        required property var modelData
                        required property int index
                        width: parent.width; height: 48
                        chosen: index === found.chosenOne
                        hintLabel: modelData.label + ", " + window.pageTitle(modelData.page)
                        onChosenChanged: if (chosen) scrolling.reveal(found_match)
                        onTapped: window.find(modelData)
                        Column {
                            x: 10; width: parent.width - 2 * x; anchors.verticalCenter: parent.verticalCenter
                            TextLabel { text: found_match.modelData.label; width: parent.width; elide: Text.ElideRight }
                            TextLabel { styleName: "male"; text: window.pageTitle(found_match.modelData.page); width: parent.width; elide: Text.ElideRight }
                        }
                    }
                }
                TextLabel { visible: sidebar.results.length === 0; x: 10; width: parent.width - 20; topPadding: 8; wrapMode: Text.WordWrap; text: qsTr("Nothing found. Try another word.") }
            }
        }
    }
    Loader {
        id: contents
        anchors { left: sidebar.right; right: parent.right; top: parent.top; bottom: parent.bottom }
        enabled: window.openedCards === 0
        // Page file from its name: internet -> InternetPage.qml
        source: window.page.charAt(0).toUpperCase() + window.page.slice(1) + "Page.qml"
    }
}
