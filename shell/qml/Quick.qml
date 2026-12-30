// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import Shell.Core

// Quick settings card above the status icons
Window {
    id: window
    property var sound: null
    property var status: null
    // Panel's right edge offset from the screen edge, the card follows the dock
    property int fromEdge: 0
    readonly property bool dock: Settings.panelDock
    readonly property int margin: Tokens.sizeSpace
    readonly property int shadow: Tokens.shadowOverhang
    readonly property int beside: dock ? shadow : margin
    readonly property bool opened: Computer.quickSettingsOpen
    property bool outputs: false
    readonly property int kraj: 20

    width: shadow + Tokens.sizeQuickWidth + beside
    height: shadow + 532 + margin
    color: "transparent"
    visible: false
    Component.onCompleted: { Frame.enqueue(window, Frame.Quick); settle() }
    onDockChanged: settle()
    onFromEdgeChanged: settle()
    readonly property int panelHeight: Tokens.panelDimension + (dock ? Tokens.sizeSpace : Tokens.space)
    onPanelHeightChanged: settle()
    function settle() { Frame.size(window, -1, panelHeight, 0, dock ? fromEdge - shadow : 0) }
    onOpenedChanged: {
        if (modeMenu.visible) modeMenu.closeUp()
        if (opened) { end.stop(); outputs = false; tile.side = 0; tile.contentY = 0; Frame.onActivation(window); visible = true; requestActivate(); area.forceActiveFocus() }
        else end.restart()
        Qt.callLater(blur)
    }
    function blur() { Glass.blur(window, opened ? area.shown : Qt.rect(0, 0, 0, 0), Tokens.radiusL, true) }
    function closeUp() { if (Computer.quickSettingsOpen) Computer.toggleQuickSettings() }
    onActiveChanged: if (!active && opened && visible) closeUp()
    Timer { id: end; interval: Tokens.durationSmall; onTriggered: window.visible = false }

    Area {
        id: area
        x: window.shadow; y: window.height - height - window.margin
        width: Tokens.sizeQuickWidth; height: contents.height
        expanded: window.opened
        onShownChanged: if (window.opened) window.blur()
        Keys.onEscapePressed: window.outputs ? window.outputs = false : window.closeUp()

        Column {
            id: contents
            width: parent.width
            Item {
                visible: !window.outputs
                width: parent.width; height: window.kraj + tile.height + Tokens.space2 + grid.spacing
            Flickable {
                id: tile
                readonly property int pageStep: 3 * (Tokens.sizeToggle + grid.spacing)
                readonly property int pageCount: Math.ceil(grid.height / pageStep)
                property int side: 0
                x: window.kraj; y: window.kraj
                width: parent.width - 2 * x; height: Math.min(grid.height, pageStep - grid.spacing)
                contentHeight: pageCount * pageStep; clip: pageCount > 1; interactive: pageCount > 1; boundsBehavior: Flickable.StopAtBounds
                function go(na) { side = Math.max(0, Math.min(pageCount - 1, na)); offset.to = side * pageStep; offset.restart() }
                onPageCountChanged: if (side >= pageCount) go(0)
                onMovementEnded: go(Math.round(contentY / pageStep))
                // Keyboard focus shows the page with the selected tile
                readonly property Item chosenItem: Window.activeFocusItem && Window.activeFocusItem.parent === grid ? Window.activeFocusItem : null
                onChosenItemChanged: if (chosenItem) { const s = Math.floor(chosenItem.y / pageStep); if (s !== side) go(s) }
                NumberAnimation { id: offset; target: tile; property: "contentY"; duration: Tokens.durationSmall; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve }
                WheelHandler {
                    enabled: tile.pageCount > 1
                    property real total: 0
                    onWheel: u => { total += u.angleDelta.y; if (Math.abs(total) >= 90) { tile.go(tile.side + (total < 0 ? 1 : -1)); total = 0 } }
                }
            Grid {
                id: grid
                columns: 2; spacing: 10
                Chooser { visible: window.status.wifi.isAvailable; character: "wifi"; label: qsTr("Wi-Fi"); is_on: window.status.wifi.value === true; onTapped: window.status.wifi.apply(!is_on) }
                Chooser { visible: window.status.bluetooth.isAvailable; character: "bluetooth"; label: qsTr("Bluetooth"); is_on: window.status.bluetooth.value === true; onTapped: window.status.bluetooth.apply(!is_on) }
                Chooser { character: "month"; label: qsTr("Dark theme"); is_on: Settings.dark; onTapped: Settings.apply("dark", !is_on) }
                Chooser { character: "sun"; label: qsTr("Night light"); is_on: Settings.nightMode; onTapped: Settings.apply("nightMode", !is_on) }
                Chooser { character: "noBell"; label: qsTr("Do not disturb"); is_on: Settings.doNotDisturb; onTapped: Settings.apply("doNotDisturb", !is_on) }
                Chooser {
                    id: powerTile
                    visible: PowerModes.choices.length > 0
                    character: PowerModes.icon; label: qsTr("Power"); status: PowerModes.title
                    is_on: PowerModes.profile !== "balanced"; opensList: true
                    onTapped: {
                        modeMenu.entries = PowerModes.choices.map(c => ({ text: c.title, icon: c.icon, isChecked: c.id === PowerModes.profile, action: () => PowerModes.choose(c.id) }))
                        modeMenu.reveal(powerTile, 0, powerTile.height + Tokens.space1, "")
                    }
                }
                Chooser {
                    id: sharingTile
                    readonly property string mode: Sharing.mode === "mine" && !Sharing.somebody ? "off" : Sharing.mode
                    character: "share"; label: qsTr("Sharing")
                    status: mode === "everyone" ? qsTr("Everyone") : mode === "mine" ? qsTr("My devices") : qsTr("Off")
                    is_on: mode !== "off"; opensList: true
                    function choose(m) {
                        if (m === "mine" && !Sharing.somebody) { window.closeUp(); Computer.openSettings("phone") }
                        else Sharing.setMode(m)
                    }
                    onTapped: {
                        modeMenu.entries = [["off", qsTr("Off")], ["mine", qsTr("My devices")], ["everyone", qsTr("Everyone")]]
                            .map(c => ({ text: c[1], isChecked: c[0] === mode, action: () => choose(c[0]) }))
                            .concat([{ text: qsTr("Sharing settings"), separated: true, action: () => { window.closeUp(); Computer.openSettings("phone") } }])
                        modeMenu.reveal(sharingTile, 0, sharingTile.height + Tokens.space1, "")
                    }
                }
                Chooser { character: "windows"; label: qsTr("Window gaps"); is_on: Settings.spaces; onTapped: Settings.apply("spaces", !is_on) }
                Chooser { character: "accessibility"; label: qsTr("Accessibility"); status: qsTr("Open"); onTapped: { window.closeUp(); Computer.openSettings("accessibility") } }
            }
            }
                Column {
                    visible: tile.pageCount > 1
                    anchors { right: parent.right; rightMargin: 7; verticalCenter: tile.verticalCenter }
                    spacing: 6
                    Repeater {
                        model: tile.pageCount
                        delegate: Rectangle {
                            required property int index
                            width: 6; height: 6; radius: 3; color: Tokens.text; opacity: index === tile.side ? 0.9 : 0.3
                            TapHandler { margin: 5; onTapped: tile.go(parent.index) }
                        }
                    }
                }
            }
            Item {
                visible: !window.outputs
                width: parent.width; height: 52
                PushButton {
                    id: mutedLook
                    x: window.kraj - 8; anchors.verticalCenter: parent.verticalCenter
                    width: Tokens.sizeControl; height: width
                    enabled: loudness.enabled
                    hintLabel: window.sound && window.sound.isMuted ? qsTr("Unmute") : qsTr("Mute")
                    onTapped: window.sound.toggleMute()
                    Character { anchors.centerIn: parent; name: window.sound ? window.sound.character : "soundOff" }
                }
                SliderBar {
                    id: loudness
                    anchors { left: mutedLook.right; right: how_many.left; margins: Tokens.space1; verticalCenter: parent.verticalCenter }
                    enabled: window.sound !== null && window.sound.output !== null
                    opacity: enabled ? 1 : 0.45
                    hintLabel: qsTr("Volume"); withoutDefault: true; step: 2
                    value: window.sound ? window.sound.loudness : 0
                    onChange: h => window.sound.apply(h)
                }
                TextLabel { id: how_many; anchors { right: parent.right; rightMargin: window.kraj; verticalCenter: parent.verticalCenter } width: 46; horizontalAlignment: Text.AlignRight; styleName: "male"; color: Tokens.text; text: qsTr("%1 %").arg(loudness.value); font.features: ({ "tnum": 1 }) }
            }
            Item {
                id: light
                readonly property var display: Backlight.displays[0] ?? null
                visible: !window.outputs && display !== null
                width: parent.width; height: 52
                Character { x: window.kraj - 8 + (Tokens.sizeControl - width) / 2; anchors.verticalCenter: parent.verticalCenter; name: "sun" }
                SliderBar {
                    anchors { left: parent.left; right: brightness.left; leftMargin: window.kraj - 8 + Tokens.sizeControl + Tokens.space1; rightMargin: Tokens.space1; verticalCenter: parent.verticalCenter }
                    hintLabel: qsTr("Brightness"); withoutDefault: true; step: 5
                    value: light.display ? light.display.percent : 0
                    onChange: h => Backlight.setAll(h)
                }
                TextLabel { id: brightness; anchors { right: parent.right; rightMargin: window.kraj; verticalCenter: parent.verticalCenter } width: 46; horizontalAlignment: Text.AlignRight; styleName: "male"; color: Tokens.text; text: qsTr("%1 %").arg(light.display ? light.display.percent : 0); font.features: ({ "tnum": 1 }) }
            }
            PushButton {
                visible: window.outputs
                width: parent.width; height: Tokens.sizeMenuFooter; inset: Tokens.space1
                hintLabel: qsTr("Back")
                onTapped: window.outputs = false
                Character { x: Tokens.space4; anchors.verticalCenter: parent.verticalCenter; name: "toLeft" }
                TextLabel { x: 48; anchors.verticalCenter: parent.verticalCenter; styleName: "headline"; text: qsTr("Sound output") }
            }
            SoundOutputs { visible: window.outputs; width: parent.width; sound: window.sound; bottomPadding: Tokens.space2 }
            PushButton {
                visible: window.outputs
                width: parent.width; height: Tokens.sizeMenuFooter; inset: Tokens.space1
                hintLabel: qsTr("More sound settings")
                onTapped: { window.closeUp(); Computer.openSettings("sound") }
                TextLabel { x: Tokens.space4; anchors.verticalCenter: parent.verticalCenter; text: parent.parent.hintLabel; color: Tokens.text2 }
            }
            Item {
                visible: !window.outputs
                width: parent.width; height: 56
                PushButton {
                    id: selection
                    x: 48; width: Math.min(outputTitle.implicitWidth + 40, toRight.x - x - Tokens.space2); height: Tokens.sizeControl
                    visible: loudness.enabled
                    hintLabel: qsTr("Choose sound output")
                    onTapped: window.outputs = true
                    TextLabel { id: outputTitle; x: Tokens.space2; width: parent.width - 36; elide: Text.ElideRight; anchors.verticalCenter: parent.verticalCenter; color: Tokens.text2; text: window.sound && window.sound.output ? window.sound.output.description : "" }
                    Character { anchors { right: parent.right; rightMargin: Tokens.space2; verticalCenter: parent.verticalCenter } name: "down"; extent: 14; tint: Tokens.text2 }
                }
                Row {
                    id: toRight
                    anchors { right: parent.right; rightMargin: window.kraj - 8 }
                    height: Tokens.sizeControl; spacing: Tokens.space1
                    TextLabel { visible: window.status.battery >= 0; height: parent.height; verticalAlignment: Text.AlignVCenter; rightPadding: Tokens.space2; styleName: "male"; text: (window.status.charging ? qsTr("Battery %1 %, charging") : qsTr("Battery %1 %")).arg(window.status.battery) }
                    IconButton { tooltip: false; character: "settings"; hintLabel: qsTr("Settings"); onTapped: { window.closeUp(); Computer.openSettings() } }
                    IconButton { tooltip: false; character: "turnOff"; hintLabel: qsTr("Shut down"); onTapped: { window.closeUp(); Computer.turnOff() } }
                }
            }
        }
    }
    PopupMenu { id: modeMenu; z: 10 }
    component Chooser: PushButton {
        id: chooser
        property string character
        property string label
        property bool is_on
        property bool opensList
        property string status: is_on ? qsTr("On") : qsTr("Off")
        width: (Tokens.sizeQuickWidth - 2 * window.kraj - 10) / 2; height: Tokens.sizeToggle
        main: is_on; backdrop: Tokens.button
        hintLabel: label
        Accessible.role: opensList ? Accessible.ButtonMenu : Accessible.CheckBox
        Accessible.checkable: !opensList
        Accessible.checked: is_on
        Character { id: iconGlyph; x: Tokens.space4; anchors.verticalCenter: parent.verticalCenter; name: chooser.character; tint: chooser.is_on ? Tokens.fillText : Tokens.text }
        Column {
            anchors { left: iconGlyph.right; leftMargin: Tokens.space3; right: parent.right; rightMargin: chooser.opensList ? Tokens.space6 : Tokens.space2; verticalCenter: parent.verticalCenter }
            TextLabel { width: parent.width; elide: Text.ElideRight; styleName: "emphasis"; text: chooser.label; color: chooser.is_on ? Tokens.fillText : Tokens.text }
            TextLabel { width: parent.width; elide: Text.ElideRight; styleName: "male"; text: chooser.status; color: chooser.is_on ? Tokens.fillText : Tokens.text2 }
        }
        Character { visible: chooser.opensList; anchors { right: parent.right; rightMargin: Tokens.space2; verticalCenter: parent.verticalCenter } name: "down"; extent: 14; tint: chooser.is_on ? Tokens.fillText : Tokens.text2 }
    }
}
