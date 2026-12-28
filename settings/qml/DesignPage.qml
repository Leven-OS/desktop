// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs
import QtCore
import Design
import Design.Core
import SettingsApp.Core

SettingsPage {
    id: page
    canRestoreLook: true
    readonly property bool ownWallpaper: Settings.wallpaper.toString() !== ""
    readonly property int halfWidth: Math.floor((contentBreadth - Tokens.space4) / 2)
    // Custom login screen being edited, without id = new
    property var proposal: null
    function changeProposal(key, h) { proposal = Object.assign({}, proposal, { [key]: h }) }
    onCastChanged: proposal = null
    readonly property int third: (contentBreadth - 2 * Tokens.space4) / 3
    parts: ({ wallpaper: qsTr("Wallpaper"), textFont: qsTr("Font"), icons: qsTr("Icons"), transparency: qsTr("Transparency and blur"), greeter: qsTr("Sign-in screen") })
    whereToSearch: ({ [qsTr("Sign-in screen")]: "greeter", [qsTr("Transparency")]: "transparency", [qsTr("Blur")]: "transparency" })

    Column {
        visible: page.cast === ""
        width: parent.width
        ThemeOptions { breadth: page.third; byClock: true }
        Group {
            visible: Settings.themeScheduled
            TimeRange { prefix: "theme"; switcher: false; fromTitle: qsTr("Dark from"); toTitle: qsTr("Light from") }
        }
        ColorSelection {}
        Group {
            label: qsTr("Make it yours")
            CardRow { further: true; character: "picture"; label: qsTr("Wallpaper"); value: page.ownWallpaper ? qsTr("Your picture") : qsTr("Matches the color"); onTapped: page.cast = "wallpaper" }
            CardRow { further: true; character: "textFont"; label: qsTr("Font"); value: Tokens.fontOption.label; onTapped: page.cast = "textFont" }
            CardRow { further: true; character: "grid"; label: qsTr("Icons"); value: (IconSets.sets.find(s => s.id === Settings.icons) ?? IconSets.sets[IconSets.sets.length - 1]).label; onTapped: page.cast = "icons" }
            CardRow { further: true; character: "design"; label: qsTr("Transparency and blur"); value: Settings.transparency === 0 ? qsTr("Off") : qsTr("%1 %").arg(Settings.transparency); onTapped: page.cast = "transparency" }
            CardRow { further: true; character: "windows"; label: qsTr("Windows and gaps"); value: Settings.spaces ? qsTr("With gaps") : qsTr("Without gaps"); onTapped: page.window.page = "windows" }
            CardRow { further: true; character: "panel"; label: qsTr("Panel and menu"); value: (Settings.panelDock ? qsTr("Dock") : qsTr("Full width")) + ", " + (Settings.panelAutohide ? qsTr("hides itself") : qsTr("always visible")); onTapped: page.window.page = "panel" }
            CardRow { further: true; character: "lockscreen"; label: qsTr("Sign-in screen"); value: !Welcome.ours ? Welcome.foreign || qsTr("Unknown") : Welcome.design === "household" ? qsTr("Family") : Welcome.custom.find(p => p.id === Welcome.design)?.label ?? qsTr("In the middle"); onTapped: page.cast = "greeter" }
        }
    }

    Column {
        visible: page.cast === "wallpaper"; width: parent.width; spacing: Tokens.space4
        Row {
            spacing: Tokens.space4
            Choice {
                width: (page.contentBreadth - Tokens.space4) / 2; previewHeight: 220
                text: qsTr("Matches the color"); chosen: !page.ownWallpaper
                onTapped: Settings.apply("wallpaper", "")
                Image { anchors.fill: parent; source: Tokens.wallpaper; sourceSize.width: 840; fillMode: Image.PreserveAspectCrop; asynchronous: true; retainWhileLoading: true }
            }
            Choice {
                width: (page.contentBreadth - Tokens.space4) / 2; previewHeight: 220
                text: page.ownWallpaper ? qsTr("Your picture") : qsTr("Choose a picture…"); chosen: page.ownWallpaper
                onTapped: selection.open()
                Rectangle { anchors.fill: parent; color: Tokens.lowered }
                Image { id: mine; anchors.fill: parent; source: Settings.wallpaper; sourceSize.width: 840; fillMode: Image.PreserveAspectCrop; asynchronous: true }
                Character { visible: !page.ownWallpaper; anchors.centerIn: parent; name: "addButton"; extent: 28 }
                TextLabel { visible: mine.status === Image.Error; anchors.fill: parent; anchors.margins: 12; text: qsTr("The picture can't be opened. Choose another one."); wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
            }
        }
        Group {
            visible: page.ownWallpaper
            SelectionRow {
                width: page.contentBreadth
                label: qsTr("Wallpaper placement"); description: qsTr("How your picture fits on the screen.")
                picked: Settings.wallpaperFit
                entries: [{ id: "crop", label: qsTr("Fill screen") }, { id: "fit", label: qsTr("Fit whole picture") }, { id: "center", label: qsTr("Center") }, { id: "tile", label: qsTr("Tile") }]
                onChosenCount: id => Settings.apply("wallpaperFit", id)
            }
        }
    }

    Column {
        visible: page.cast === "greeter"
        width: parent.width; spacing: Tokens.space4
        Notice { width: parent.width; text: Welcome.error; onClosed: Welcome.closeError() }
        Notice {
            width: parent.width; kind: "info"; closable: false
            text: Welcome.ours ? "" : (Welcome.foreign ? qsTr("Another screen greets you after turning on: %1.").arg(Welcome.foreign) : qsTr("It can't be told which screen greets you after turning on.")) + (Welcome.canTurnOn ? "" : " " + qsTr("Ours isn't installed in this system."))
            TextButton { visible: Welcome.canTurnOn; main: true; enabled: !Welcome.working; text: qsTr("Use ours"); onTapped: Welcome.turn_on() }
        }
        Flow {
            visible: page.proposal === null
            width: parent.width; spacing: Tokens.space4
            readonly property var choices: [{ id: "centered", label: qsTr("In the middle"), arrangement: "centered" }, { id: "household", label: qsTr("Family"), arrangement: "household" }].concat(Welcome.custom)
            id: looks
            Repeater {
                model: looks.choices.length
                delegate: Choice {
                    id: choice
                    required property int index
                    readonly property var p: looks.choices[index] ?? looks.choices[0]
                    width: page.halfWidth; previewHeight: Math.round(width * 0.54)
                    enabled: !Welcome.working
                    text: p.label; chosen: Welcome.design === p.id
                    onTapped: Welcome.choose(p.id)
                    GreeterPreview { anchors.fill: parent; household: choice.p.arrangement === "household"; background_mode: choice.p.background_mode ?? ""; darkening: choice.p.darkening ?? 30 }
                }
            }
            Choice {
                width: page.halfWidth; previewHeight: Math.round(width * 0.54)
                enabled: !Welcome.working
                text: qsTr("Add your own…")
                onTapped: pickWelcome.open()
                Rectangle { anchors.fill: parent; color: Tokens.lowered }
                Character { anchors.centerIn: parent; name: "addButton"; extent: 28 }
            }
        }
        Row {
            readonly property var mine: Welcome.custom.find(p => p.id === Welcome.design) ?? null
            readonly property bool arePresent: Welcome.custom.some(p => p.id === Welcome.design)
            id: withMine
            visible: arePresent && page.proposal === null
            spacing: Tokens.space2
            TextButton { enabled: !Welcome.working; text: qsTr("Edit"); hintLabel: qsTr("Edit: %1").arg(withMine.mine?.label ?? ""); onTapped: page.proposal = Object.assign({}, withMine.mine) }
            TextButton { enabled: !Welcome.working; text: qsTr("Remove"); hintLabel: qsTr("Remove: %1").arg(withMine.mine?.label ?? ""); onTapped: Welcome.remove(withMine.mine.id) }
        }
        Column {
            visible: page.proposal !== null
            width: parent.width; spacing: Tokens.space4
            Cutout { width: parent.width; height: Math.round(width * 0.5); GreeterPreview { anchors.fill: parent; household: page.proposal?.arrangement === "household"; background_mode: page.proposal?.background_mode ?? ""; darkening: page.proposal?.darkening ?? 30 } }
            Group {
                first: true
                CardRow {
                    label: qsTr("Layout")
                    Switching { options: [["centered", qsTr("In the middle")], ["household", qsTr("Family")]]; value: page.proposal?.arrangement ?? "centered"; onChosenCount: h => page.changeProposal("arrangement", h) }
                }
                SliderRow {
                    width: page.contentBreadth
                    label: qsTr("Darken the picture"); description: qsTr("So the clock stays readable.")
                    valueText: qsTr("%1 %").arg(page.proposal?.darkening ?? 30)
                    sliderBar { least: 20; most: 80; step: 5; defaults: 30; value: page.proposal?.darkening ?? 30 }
                    onChange: h => page.changeProposal("darkening", h)
                }
            }
            Row {
                spacing: Tokens.space2
                TextButton { main: true; enabled: !Welcome.working; text: qsTr("Use"); onTapped: { const v = page.proposal; page.proposal = null; if (v.id) Welcome.modify(v.id, v.label, v.arrangement, v.darkening); else Welcome.add(v.background_mode, v.label, v.arrangement, v.darkening) } }
                TextButton { text: qsTr("Cancel"); onTapped: page.proposal = null }
            }
        }
        TextLabel { width: parent.width; wrapMode: Text.Wrap; color: Tokens.text2; text: qsTr("Everyone on this computer sees it after turning on, so an administrator confirms the change.") + (page.proposal === null && !looks.choices.some(p => p.id === Welcome.design && p.background_mode) ? " " + qsTr("The wallpaper and colors are those of whoever is signing in.") : "") }
    }

    Flow {
        visible: page.cast === "textFont"
        width: parent.width; spacing: Tokens.space4
        Repeater {
            model: Tokens.fonts
            delegate: Choice {
                id: demo
                required property var modelData
                width: Math.floor(page.third); previewHeight: 84
                text: modelData.label; chosen: Tokens.fontOption.id === modelData.id
                onTapped: Settings.apply("textFont", modelData.id)
                Rectangle { anchors.fill: parent; color: Tokens.backdrop }
                TextLabel { x: Tokens.space4; anchors.verticalCenter: parent.verticalCenter; text: "Ag"; font { family: demo.modelData.accentFamily; pixelSize: 38; weight: Tokens.weightHeading } }
                TextLabel { anchors { right: parent.right; rightMargin: Tokens.space4; verticalCenter: parent.verticalCenter } text: "ěšč ďťň\n10:24"; horizontalAlignment: Text.AlignRight; font.family: demo.modelData.text }
            }
        }
    }

    Flow {
        visible: page.cast === "icons"
        width: parent.width; spacing: Tokens.space4
        Repeater {
            model: IconSets.sets
            delegate: Choice {
                id: pack
                required property var modelData
                width: Math.floor((page.contentBreadth - Tokens.space4) / 2); previewHeight: 84
                text: modelData.label; chosen: Settings.icons === modelData.id
                onTapped: Settings.apply("icons", modelData.id)
                Rectangle { anchors.fill: parent; color: Tokens.backdrop }
                Row {
                    anchors.centerIn: parent; spacing: Tokens.space4
                    Repeater {
                        model: pack.modelData.preview
                        delegate: Image { required property url modelData; width: 44; height: 44; source: modelData; sourceSize: Qt.size(44 * Screen.devicePixelRatio, 44 * Screen.devicePixelRatio); asynchronous: true }
                    }
                }
            }
        }
    }

    Group {
        visible: page.cast === "transparency"; first: true
        SliderRow {
            width: page.contentBreadth
            label: qsTr("Transparency")
            description: Settings.transparency > Tokens.legibleUpTo ? qsTr("Text may be harder to read.") : qsTr("How much of the wallpaper shows through.")
            valueText: Settings.transparency === 0 ? qsTr("Off") : qsTr("%1 %").arg(Settings.transparency)
            sliderBar { least: 0; most: 100; step: 5; defaults: 50; value: Settings.transparency }
            onChange: h => Settings.apply("transparency", h)
        }
        SliderRow {
            width: page.contentBreadth
            label: qsTr("Blur")
            description: Settings.transparency === 0 ? qsTr("Has no effect while transparency is off.") : qsTr("Softens the wallpaper behind text.")
            valueText: Settings.blurring === 0 ? qsTr("Off") : qsTr("%1 %").arg(Math.round(Settings.blurring / 15 * 100))
            sliderBar { least: 0; most: 15; defaults: 12; value: Settings.blurring }
            onChange: h => Settings.apply("blurring", h)
        }
    }
    FileDialog {
        id: selection
        title: qsTr("Choose a wallpaper")
        currentFolder: StandardPaths.writableLocation(StandardPaths.PicturesLocation)
        nameFilters: [qsTr("Pictures") + " (*.jpg *.jpeg *.png *.webp)"]
        onAccepted: Settings.apply("wallpaper", selectedFile)
    }
    FileDialog {
        id: pickWelcome
        title: qsTr("Choose a picture for the sign-in screen")
        currentFolder: StandardPaths.writableLocation(StandardPaths.PicturesLocation)
        nameFilters: [qsTr("Pictures") + " (*.jpg *.jpeg *.png *.webp)"]
        onAccepted: page.proposal = { label: decodeURIComponent(selectedFile.toString().replace(/^.*\//, "").replace(/\.[^.]*$/, "")).slice(0, 60) || qsTr("Your picture"), arrangement: Welcome.custom.find(p => p.id === Welcome.design)?.arrangement ?? Welcome.design, background_mode: selectedFile.toString(), darkening: 30 }
    }
}
