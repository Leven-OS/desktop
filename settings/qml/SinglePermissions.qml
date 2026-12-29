// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

// Permissions of one app: what it has or wanted, more folders after a click
Column {
    id: permissions
    readonly property var a: Access.revealed
    readonly property string whichOne: a.id ?? ""
    readonly property var smi: a.smi ?? []
    readonly property bool flatpak: a.kind === "flatpak"
    readonly property bool isPossible: flatpak || a.kind === "windows"
    readonly property bool everything: smi.includes("files")
    property bool following: false
    onWhichOneChanged: following = false
    function ma(p) { return smi.includes(p) || (a.wanted ?? []).includes(p) }
    readonly property var shownFolders: everything ? [] : Object.keys(words.folders).filter(s => (following || ma(s)) && (flatpak || s !== "area"))
    readonly property bool allFolders: shownFolders.length === (flatpak ? 6 : 5)
    function answer(kind) { return (Privacy.grant[kind] ?? []).find(x => x.id === whichOne) }
    readonly property bool hasAnswered: ["camera", "place", "shot", "background_mode"].some(d => !!answer(d))
    AppPermissions { id: words }
    Loader { id: loadingResult; source: "NotificationRules.qml" }

    component Permission: SwitcherRow {
        property string permission
        readonly property var word: words.one[permission] ?? ["", "", ""]
        visible: permissions.isPossible && permissions.ma(permission)
        character: word[0]; label: word[1]; description: word[2]
        is_on: permissions.smi.includes(permission); onChange: yes => Access.apply(permission, yes)
    }
    component Query: SwitcherRow {
        property string kind
        readonly property var hadDraft: permissions.answer(kind)
        visible: permissions.flatpak
        description: !hadDraft ? qsTr("It has to ask you first") : hadDraft.allowed ? qsTr("You allowed it") : qsTr("You don't allow it")
        is_on: !hadDraft || hadDraft.allowed; onChange: yes => Privacy.apply(kind, permissions.whichOne, yes)
    }

    Notice { text: Access.error; onClosed: Access.closeError() }
    Notice { text: Privacy.error; onClosed: Privacy.closeError() }
    Notice { kind: "warning"; closable: false; text: permissions.smi.includes("system") ? qsTr("This app may start other programs on the computer, so it can get around what you turn off here.") : "" }
    TextLabel { visible: permissions.isPossible; width: parent.width; bottomPadding: Tokens.space2; styleName: "male"; wrapMode: Text.WordWrap; text: qsTr("Changes apply after you close the app and open it again.") }
    Explanation {
        visible: !permissions.isPossible
        headline: qsTr("This app can't be limited.")
        text: permissions.a.kind === "appimage" ? qsTr("It's from a downloaded file and it can do everything you can. If you don't trust it, remove it in the App Store.")
            : permissions.a.kind === "wine" ? qsTr("It's a program for Windows added by hand, and it can do everything you can. Remove it with its own uninstaller.")
            : permissions.a.system ? qsTr("It's part of the system and it can do everything you can.") : qsTr("It's installed on the computer and it can do everything you can.")
    }
    Group {
        first: true
        CardRow {
            visible: !!permissions.a.launcher
            label: permissions.a.version ? qsTr("Version %1").arg(permissions.a.version) : permissions.a.label ?? ""
            description: permissions.a.system ? qsTr("Part of the system, removing it is not recommended.") : ""
            TextButton { visible: !!permissions.a.store && !permissions.a.protect; text: qsTr("Remove…"); onTapped: Access.removeInStore() }
            TextButton { text: qsTr("Open"); onTapped: Access.openApp() }
        }
    }
    Group {
        visible: permissions.isPossible
        label: qsTr("Files and folders")
        Permission { permission: "files" }
        Repeater {
            model: permissions.shownFolders.length
            delegate: SwitcherRow {
                required property int index
                readonly property string folder: permissions.shownFolders[index] ?? ""
                character: "folder"; label: words.folders[folder] ?? ""
                is_on: permissions.smi.includes(folder); onChange: yes => Access.apply(folder, yes)
            }
        }
        CardRow {
            visible: !permissions.everything && !permissions.allFolders
            label: qsTr("Allow another folder"); description: permissions.flatpak ? qsTr("Without it, the app sees only the files you open in it.") : qsTr("Without it, the program sees only its own folder in Documents.")
            further: true; onTapped: permissions.following = true
        }
    }
    Group {
        visible: permissions.isPossible && ["internet", "sound", "devices", "printing"].some(permissions.ma) || permissions.a.kind === "windows"
        label: qsTr("Internet and devices")
        Permission { permission: "internet" }
        Permission { permission: "sound" }
        Permission { permission: "devices"; visible: permissions.isPossible && (permissions.ma(permission) || !permissions.flatpak) }
        Permission { permission: "printing" }
    }
    Group {
        visible: permissions.flatpak
        label: qsTr("What it asks for")
        Query { visible: permissions.flatpak && !permissions.smi.includes("devices"); kind: "camera"; character: "camera"; label: qsTr("Camera") }
        Query { kind: "place"; character: "place"; label: qsTr("Location") }
        Query { kind: "shot"; character: "screen"; label: qsTr("Pictures of the screen") }
    }
    Group {
        label: qsTr("Notifications and background"); visible: permissions.a.kind !== "windows"
        SwitcherRow {
            visible: !!loadingResult.item && permissions.a.kind !== "windows"
            character: "bell"; label: qsTr("Notifications")
            is_on: !!loadingResult.item && loadingResult.item.allowed(permissions.whichOne); onChange: yes => loadingResult.item.apply(permissions.whichOne, yes)
        }
        Query { kind: "background_mode"; character: "windows"; label: qsTr("Running in the background"); description: qsTr("It may go on working after you close its window.") }
    }
    Group {
        visible: permissions.isPossible && (!!permissions.a.changed || permissions.flatpak && permissions.hasAnswered)
        CardRow {
            label: qsTr("Restore what it had"); description: qsTr("As it was right after installing.")
            TextButton { text: qsTr("Restore"); onTapped: { Access.undo(); for (const d of ["camera", "place", "shot", "background_mode"]) if (permissions.answer(d)) Privacy.forget(d, permissions.whichOne) } }
        }
    }
}
