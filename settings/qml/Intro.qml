// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import SettingsApp.Core

// First login welcome: a few skippable questions, choices apply immediately
AppWindow {
    id: window
    defaults: Qt.size(860, 620); minimumWidth: 640; minimumHeight: 480
    visible: true
    title: qsTr("Welcome")
    property string step: steps[0]
    // Only steps possible on this computer; services report while the user picks a size
    readonly property var steps: ["extent", "design", "wifi", "updates", "mint", "files", "done"].filter(k =>
        k === "extent" ? Screens.list.length > 0 : k === "wifi" ? Internet.is_running && Internet.hasWifi : k === "updates" ? SystemUpdate.supported
        : k === "mint" ? Cinnamon.found : k === "files" ? Backups.available : true)
    readonly property int order: Math.max(0, steps.indexOf(step))
    Component.onCompleted: { for (const o of Screens.list) Screens.setHighestFrequency(o.id) }
    function go(o) { step = steps[Math.max(0, Math.min(steps.length - 1, order + o))]; page.contentY = 0 }
    function further() {
        if (step === "done") { close(); return }
        if (step === "mint") take_over()
        // Goes on by itself once it is switched on; a closed password dialog leaves the question here
        if (step === "updates" && !SystemUpdate.automatically) { SystemUpdate.setAutomatic(true); return }
        go(1)
    }
    function take_over() {
        if (wallpaper.visible && wallpaper.is_on) { Settings.apply("wallpaper", Cinnamon.wallpaper.toString()); Settings.apply("tint", "wallpaper") }
        if (!app.visible || !app.is_on) return
        if (Cinnamon.panel.length) Settings.apply("pinnedPanel", Cinnamon.panel)
        if (Cinnamon.menu.length) Settings.apply("pinnedMenu", Cinnamon.menu.concat(Settings.pinnedMenu.filter(a => !Cinnamon.menu.includes(a))))
    }
    Connections {
        target: SystemUpdate
        function onChanged() { if (window.step === "updates" && SystemUpdate.automatically && !SystemUpdate.working) { if (Programs.hasStore) Updates.setAutomatic(true); window.go(1) } }
    }
    onClosing: Settings.apply("introDone", true)
    readonly property var wifiNetwork: Internet.site.find(s => s.status === "attached")

    CardPage {
        id: page
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: below.top }
        headline: ({ extent: qsTr("What size is easy to read?"), design: qsTr("Dark or light?"), wifi: qsTr("Connect to the internet"), updates: qsTr("Keep the computer up to date by itself?"), mint: qsTr("Bring your things from Linux Mint?"), files: qsTr("Bring files from the old computer?"), done: qsTr("All set") })[window.step]
        TextLabel {
            width: page.contentBreadth; wrapMode: Text.WordWrap; bottomPadding: Tokens.space5; color: Tokens.text2
            text: ({ extent: qsTr("Text, buttons and icons change right away. Pick what your eyes like."), design: qsTr("It changes right away, so you can try both."),
                     wifi: window.wifiNetwork ? qsTr("You are connected to %1.").arg(window.wifiNetwork.label) : qsTr("Pick your network. You can also do it later."),
                     updates: SystemUpdate.automatically ? qsTr("It is switched on. You can change it in Settings.") : qsTr("The system updates only while the computer is being turned on, never while you work. If the new version didn't work, it returns to this one. You will be asked for your password."),
                     files: qsTr("Documents, photos and music from Windows. Now or any time later in Settings, under Backups."),
                     mint: qsTr("We found your settings on this computer. We only copy them, Linux Mint stays as it was."), done: qsTr("You can change everything later in Settings. Just type there, or right in the menu, what you want to change.") })[window.step]
        }
        Column {
            visible: window.step === "extent"
            width: page.contentBreadth; spacing: Tokens.space4
            Repeater {
                model: Screens.list.length
                delegate: Column {
                    id: screen
                    required property int index
                    width: parent.width; spacing: Tokens.space2
                    TextLabel { visible: Screens.list.length > 1; styleName: "emphasis"; text: options.details.label }
                    ScaleOptions { id: options; width: parent.width; queued: Math.max(3, details.options.length); previewHeight: 120; details: Screens.list[screen.index] ?? ({ label: "", options: [] }) }
                }
            }
        }
        Column {
            visible: window.step === "design"
            width: page.contentBreadth
            ThemeOptions { breadth: (parent.width - spacing) / 2; previewHeight: 170 }
            ColorSelection {}
        }
        Notice { visible: window.step === "wifi" && text !== ""; text: Internet.error; onClosed: Internet.closeError() }
        Loader { width: page.contentBreadth; active: window.step === "wifi"; visible: active; sourceComponent: Wifi {} }
        Notice { visible: window.step === "updates" && text !== ""; text: SystemUpdate.hasFailed ? qsTr("It couldn't be switched on. You can do it later in Settings.") : ""; onClosed: SystemUpdate.closeUp() }
        TakeOver { visible: window.step === "files"; first: true }
        Group {
            visible: window.step === "mint"
            width: page.contentBreadth; first: true
            SwitcherRow { id: wallpaper; visible: Cinnamon.wallpaper.toString() !== ""; width: parent.width; character: "picture"; label: qsTr("Wallpaper"); description: qsTr("Colors will match it."); is_on: true; onChange: yes => is_on = yes }
            SwitcherRow { id: app; visible: Cinnamon.names.length > 0; width: parent.width; character: "doPin"; label: qsTr("Pinned apps"); description: Cinnamon.names.join(", "); is_on: true; onChange: yes => is_on = yes }
        }
    }
    Item {
        id: below
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: page.margin; rightMargin: page.margin }
        height: 72
        TextButton { visible: window.order > 0; anchors.verticalCenter: parent.verticalCenter; text: qsTr("Back"); onTapped: window.go(-1) }
        Row {
            anchors.centerIn: parent; spacing: Tokens.space2
            Accessible.role: Accessible.StaticText
            Accessible.name: qsTr("Step %1 of %2").arg(window.order + 1).arg(window.steps.length)
            Repeater { model: window.steps.length; delegate: Rectangle { required property int index; width: 8; height: 8; radius: 4; color: index === window.order ? Tokens.accent : Tokens.is_active } }
        }
        Row {
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: Tokens.space2
            readonly property bool asks: window.step === "updates" && !SystemUpdate.automatically
            TextButton { visible: window.step === "mint" || parent.asks; text: window.step === "mint" ? qsTr("Start fresh") : qsTr("Not now"); onTapped: window.go(1) }
            TextButton {
                id: following
                main: true; focus: true
                enabled: !SystemUpdate.working
                text: window.step === "done" ? qsTr("Start using the computer") : window.step === "mint" ? qsTr("Bring it") : parent.asks ? qsTr("Switch it on") : window.step === "wifi" && !window.wifiNetwork ? qsTr("Not now") : qsTr("Next")
                onTapped: window.further()
                Component.onCompleted: forceActiveFocus()
            }
        }
    }
}
