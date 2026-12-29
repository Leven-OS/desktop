// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtCore
import QtQuick
import QtQuick.Layouts
import Design
import Design.Core
import Shell.Core

Window {
    id: window
    // Panel's left edge offset from the screen edge, the menu follows the dock
    property int fromEdge: 0
    readonly property bool dock: Settings.panelDock
    readonly property int margin: Tokens.sizeSpace
    readonly property int beside: dock ? shadow : margin
    readonly property int panelHeight: Tokens.panelDimension + (dock ? Tokens.sizeSpace : Tokens.space)
    property bool letters: false
    readonly property int kraj: Tokens.space6
    readonly property int text: kraj + Tokens.space3
    readonly property int shadow: Tokens.shadowOverhang
    readonly property bool isSearching: searching.text.trim().length > 0
    property bool opened: Computer.menuOpened

    width: Tokens.sizeMenuWidth + beside + shadow
    height: Math.min(Tokens.sizeMenuHeight, Screen.height - Tokens.panelDimension - 3 * margin) + margin + shadow
    color: "transparent"
    visible: false
    Component.onCompleted: { Frame.enqueue(window, Frame.Menu); settle() }
    onDockChanged: settle()
    onFromEdgeChanged: settle()
    onPanelHeightChanged: settle()
    function settle() { Frame.size(window, -1, panelHeight, dock ? fromEdge - shadow : 0) }

    onOpenedChanged: {
        if (opened) {
            end.stop()
            searching.text = ""; allItems.category = ""; allItems.restore(); results.prepare(); letters = false; list.currentIndex = -1; list.positionViewAtBeginning()
            Frame.onActivation(window); visible = true
            requestActivate()
            searching.takeFocus()
            blur(true)
        } else {
            menu.closeUp()
            blur(false)
            end.restart()
        }
    }
    function blur(yes) { Glass.blur(window, yes ? area.shown : Qt.rect(0, 0, 0, 0), Tokens.radiusL, true) }
    function closeUp() { if (Computer.menuOpened) Computer.toggleMenu() }
    onActiveChanged: if (!active && opened && visible) closeUp()
    Timer { id: end; interval: Tokens.durationSmall; onTriggered: window.visible = false }
    Connections { target: Computer; function onSearching(text) { searching.text = text } }

    // Kept outside the button: closing the grid destroys the letter and its code
    function jump(line) {
        letters = false
        // The list only estimates heights the first time, so position twice
        list.positionViewAtIndex(line, ListView.Beginning)
        list.forceLayout()
        list.positionViewAtIndex(line, ListView.Beginning)
        searching.takeFocus()
    }
    App { id: allItems; searchField: searching.text; frequent: Settings.menuFrequent ? 5 : 0; onCountEdited: list.currentIndex = window.isSearching && list.count > 0 ? 0 : -1 }
    Results { id: results; app: allItems }
    App { id: pinned; onlyKind: Settings.pinnedMenu }

    function following(i) { return i + 1 < pinned.count ? pinned.ids[i + 1] : "" }
    function launch(model, line) { if (model.launch(line)) closeUp() }

    Area {
        id: area
        x: window.beside
        y: window.shadow
        width: Tokens.sizeMenuWidth
        height: window.height - window.shadow - window.margin
        expanded: window.opened
        onShownChanged: if (window.opened) window.blur(true)

        Rectangle { width: parent.width; height: head; readonly property int head: Tokens.sizeSearch + 2 * Tokens.space4; color: Tokens.bar; topLeftRadius: Tokens.radiusL; topRightRadius: Tokens.radiusL }
        Field {
            id: searching
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: Tokens.space4; leftMargin: window.kraj; rightMargin: window.kraj }
            height: Tokens.sizeSearch
            character: "searchField"; hint: qsTr("Search apps, files and settings")
            input.focus: true
            onTextChanged: window.letters = false
            onCancelled: menu.visible ? menu.closeUp() : window.letters ? window.letters = false : window.isSearching ? text = "" : window.closeUp()
            input.Keys.onDownPressed: list.currentIndex = Math.min(list.count - 1, list.currentIndex + 1)
            input.Keys.onUpPressed: list.currentIndex = Math.max(window.isSearching ? 0 : -1, list.currentIndex - 1)
            onConfirmed: if (list.currentIndex >= 0) window.launch(results, list.currentIndex)
        }

        ListView {
            id: list
            anchors { left: parent.left; right: parent.right; top: searching.bottom; bottom: footer.top; topMargin: Tokens.space4 }
            clip: true
            // Not visible: a hidden list loses its section header and jumps to the start
            opacity: window.letters ? 0 : 1; enabled: !window.letters
            model: results
            onCountChanged: if (window.isSearching && currentIndex < 0 && count > 0) currentIndex = 0
            section.property: "partition"
            section.delegate: PushButton {
                required property string section
                x: window.kraj; width: list.width - 2 * x; height: section ? Tokens.sizeMenuHeading : 0
                visible: section !== ""
                activeFocusOnTab: false
                enabled: !window.isSearching
                hintLabel: section
                Accessible.role: Accessible.Heading
                onTapped: window.letters = true
                TextLabel { x: Tokens.space3 + 6; anchors.verticalCenter: parent.verticalCenter; styleName: "emphasis"; color: Tokens.accent; text: parent.parent.section }
            }
            currentIndex: -1
            keyNavigationEnabled: false
            highlightMoveDuration: 0
            boundsBehavior: Flickable.StopAtBounds
            bottomMargin: Tokens.space2

            header: Column {
                // Keeps pinned items from staying scrolled away after search
                onHeightChanged: Qt.callLater(list.positionViewAtBeginning)
                width: list.width
                Item { width: 1; height: Tokens.space3; visible: !window.isSearching }
                Headline { visible: !window.isSearching && pinned.count > 0; text: qsTr("Pinned") }
                Grid {
                    visible: !window.isSearching && pinned.count > 0
                    columns: 6
                    x: Tokens.space5; topPadding: Tokens.space1; bottomPadding: Tokens.space4
                    Repeater {
                        model: pinned
                        delegate: PushButton {
                            id: tile
                            required property int index
                            required property string ident
                            required property string name
                            required property string marker
                            visible: index < 12
                            width: (list.width - 2 * Tokens.space5) / 6
                            height: visible ? Tokens.sizeMenuTile : 0
                            hintLabel: name
                            onTapped: window.launch(pinned, index)
                            onRightClick: (x, y) => menu.reveal(tile, x, y, ident)
                            dragData: ({ "application/x-leven-app": ident })
                            // Dropping another app here moves it to this place
                            DropArea {
                                anchors.fill: parent
                                keys: ["application/x-leven-app"]
                                onDropped: d => { const id = d.getDataAsString("application/x-leven-app"); Settings.placeInMenu(id, d.x < width / 2 ? tile.ident : window.following(tile.index)); d.accept(Qt.CopyAction) }
                            }
                            Icon { id: marker; anchors.horizontalCenter: parent.horizontalCenter; y: Tokens.space3; sourceRef: tile.marker; extent: Tokens.iconTile }
                            TextLabel { anchors { top: marker.bottom; topMargin: Tokens.space2; left: parent.left; right: parent.right; margins: 1 } text: tile.name; wrapMode: Text.Wrap; maximumLineCount: 2; lineHeight: 0.95; elide: Text.ElideRight; horizontalAlignment: Text.AlignHCenter; styleName: "male"; color: Tokens.text }
                        }
                    }
                }
                Headline { visible: !window.isSearching; text: qsTr("All apps") }
                Item {
                    visible: !window.isSearching
                    width: list.width; height: visible ? Tokens.sizeBar : 0
                    Row {
                    x: window.kraj; anchors.verticalCenter: parent.verticalCenter; spacing: Tokens.space1
                    Repeater {
                        model: [["", qsTr("All")], ["internet", qsTr("Internet")], ["office", qsTr("Office")], ["media", qsTr("Media")], ["games", qsTr("Games")], ["tools", qsTr("Tools")]]
                        delegate: PushButton {
                            id: category
                            required property var modelData
                            width: label.implicitWidth + 2 * Tokens.space3
                            height: Tokens.sizeTargetMin
                            chosen: allItems.category === modelData[0]
                            hintLabel: modelData[1]
                            onTapped: { allItems.category = modelData[0]; list.currentIndex = -1 }
                            TextLabel { id: label; anchors.centerIn: parent; text: category.modelData[1]; styleName: category.chosen ? "emphasis" : "text"; color: category.chosen ? Tokens.text : Tokens.text2 }
                        }
                    }
                    }
                }
                Item { width: 1; height: Tokens.space2; visible: !window.isSearching }
            }

            // Wrapper, ListView sets the row's x itself
            delegate: Item {
                id: entry
                required property int index
                required property string ident
                required property string name
                required property string description
                required property string marker
                required property int kind
                width: list.width; height: Tokens.sizeMenuRow
                PushButton {
                    id: line
                    anchors { fill: parent; leftMargin: window.kraj; rightMargin: window.kraj }
                    chosen: entry.ListView.isCurrentItem
                    dragData: entry.kind === 0 ? ({ "application/x-leven-app": entry.ident }) : null
                    hintLabel: entry.kind ? entry.name + ", " + entry.description : entry.name
                    onTapped: window.launch(results, entry.index)
                    onRightClick: (x, y) => { if (entry.kind !== 1 && entry.kind !== 2) menu.reveal(line, x, y, entry.ident) }
                    Icon { id: iconGlyph; x: Tokens.space3; anchors.verticalCenter: parent.verticalCenter; sourceRef: entry.marker; extent: Tokens.iconRow }
                    TextLabel { anchors { left: iconGlyph.right; leftMargin: Tokens.space4; right: kde.left; rightMargin: Tokens.space3; verticalCenter: parent.verticalCenter } text: entry.name; elide: Text.ElideMiddle }
                    TextLabel { id: kde; anchors { right: parent.right; rightMargin: Tokens.space3; verticalCenter: parent.verticalCenter } width: Math.min(implicitWidth, parent.width * 0.4); styleName: "male"; color: Tokens.text2; text: entry.kind ? entry.description : ""; elide: Text.ElideLeft }
                }
            }

            TextLabel { visible: list.count === 0 && !results.working; y: window.isSearching ? 12 : (list.headerItem ? list.headerItem.height : 0) + 12; x: window.text; color: Tokens.text2; text: window.isSearching ? qsTr("Nothing found. Try a shorter word.") : qsTr("There are no apps here yet.") }
        }

        Item {
            id: letterSelection
            visible: window.letters
            anchors.fill: list
            PushButton {
                id: back
                x: Tokens.space3; width: parent.width - 2 * Tokens.space3; height: Tokens.sizeMenuHeading
                hintLabel: qsTr("Back to the list")
                onTapped: window.letters = false
                Character { x: Tokens.space2; anchors.verticalCenter: parent.verticalCenter; name: "toLeft"; extent: 16 }
                TextLabel { x: 32; anchors.verticalCenter: parent.verticalCenter; styleName: "emphasis"; text: qsTr("Jump to a letter") }
            }
            Grid {
                anchors { top: back.bottom; topMargin: Tokens.space4; horizontalCenter: parent.horizontalCenter }
                columns: 8; spacing: Tokens.space1
                Repeater {
                    model: window.letters ? allItems.letters() : []
                    delegate: PushButton {
                        required property var modelData
                        width: 60; height: 48
                        enabled: modelData.line >= 0
                        hintLabel: modelData.letter
                        onTapped: window.jump(modelData.line)
                        TextLabel { anchors.centerIn: parent; styleName: "headline"; text: parent.parent.modelData.letter; opacity: parent.parent.enabled ? 1 : 0.3 }
                    }
                }
            }
        }

        Rectangle {
            id: footer
            color: Tokens.bar; bottomLeftRadius: Tokens.radiusL; bottomRightRadius: Tokens.radiusL
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: Tokens.sizeMenuFooter
            Avatar { id: photo; x: window.text; anchors.verticalCenter: parent.verticalCenter; extent: 32; name: Computer.user_time }
            TextLabel { anchors { left: photo.right; leftMargin: Tokens.space3; verticalCenter: parent.verticalCenter } styleName: "emphasis"; text: Computer.user_time }
            Row {
                anchors { right: parent.right; rightMargin: window.kraj + Tokens.space1; verticalCenter: parent.verticalCenter }
                spacing: Tokens.space1
                Repeater {
                    model: [["doc", qsTr("Documents"), StandardPaths.DocumentsLocation], ["downloads", qsTr("Downloads"), StandardPaths.DownloadLocation], ["picture", qsTr("Pictures"), StandardPaths.PicturesLocation], ["settings", qsTr("Settings")], ["lockscreen", qsTr("Lock")], ["turnOff", qsTr("Shut down")]]
                    delegate: PushButton {
                        required property var modelData
                        visible: modelData.length < 3 || StandardPaths.locate(modelData[2], "", StandardPaths.LocateDirectory).toString() !== ""
                        width: Tokens.sizeControl; height: width; corner: Tokens.radiusS
                        hintLabel: modelData[1]
                        onTapped: { window.closeUp(); modelData.length > 2 ? Qt.openUrlExternally(StandardPaths.writableLocation(modelData[2])) : modelData[0] === "lockscreen" ? Computer.lock() : modelData[0] === "turnOff" ? Computer.turnOff() : Computer.openSettings() }
                        Character { anchors.centerIn: parent; name: modelData[0] }
                    }
                }
            }
        }

        PopupMenu {
            id: menu
            entries: subject.startsWith("/") ? [{ text: qsTr("Open its folder"), action: () => { results.openFolder(subject); window.closeUp() } }] : [
                { text: Settings.pinnedMenu.includes(subject) ? qsTr("Unpin from menu") : qsTr("Pin to menu"), action: () => Settings.toggleMenu(subject) },
                { text: Settings.pinnedPanel.includes(subject) ? qsTr("Unpin from panel") : qsTr("Pin to panel"), action: () => Settings.togglePanel(subject) }
            ]
        }
    }
    component Headline: Item {
        property alias text: textLabel.text
        width: list.width; height: visible ? Tokens.sizeTargetMin : 0
        Accessible.role: Accessible.Heading; Accessible.name: text
        TextLabel { id: textLabel; x: window.text; anchors.verticalCenter: parent.verticalCenter; styleName: "emphasis" }
    }
}
