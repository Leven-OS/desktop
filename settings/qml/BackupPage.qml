// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs
import Design
import SettingsApp.Core

SettingsPage {
    id: page
    readonly property var s: Backups.status
    readonly property bool is_on: !!s.is_on
    readonly property string work: s.work ?? ""
    readonly property var drives: s.drives ?? []
    readonly property var folders: s.folders ?? []
    readonly property var found: s.found ?? []
    readonly property var result: s.result ?? ({})
    readonly property var recovery: s.recovery ?? ({})
    readonly property var waiting: result.waiting ?? []
    readonly property var progress: s.progress ?? []
    readonly property real ratio: progress.length && progress[3] > 0 ? Math.min(1, progress[2] / progress[3]) : 0
    readonly property bool attached: !!s.volume
    // Links and special files do not spoil the backup, but the user should know
    readonly property var faults: result.faults ?? []
    property var undoButton: ({})

    function when(t) { return new Date(t).toLocaleString(Qt.locale(), Locale.ShortFormat) }
    function extent(b) { return old.extent(b) }
    function proc(d) {
        return { Access: qsTr("It can't be read."), ChangedDuring: qsTr("A program was just writing to it."), LinkItem: qsTr("A link to another place, only the place itself can be backed up."),
            OtherDisk: qsTr("It is on another drive."), LongTitle: qsTr("The name is too long for the drive."), Special: qsTr("Not an ordinary file."),
            RootMissing: qsTr("The folder is empty or missing. The backup keeps its files."), Big: qsTr("Too big for the drive."), BrokenOne: qsTr("The copy on the drive is damaged.") }[d] ?? qsTr("It couldn't be saved.")
    }
    function problem(k) { return old.problem(k) }
    readonly property string end: result.end === "Cancelled" ? "" : result.end ?? ""
    readonly property string statusHeading: work === "backup" ? qsTr("Backing up…") : !s.isComplete ? qsTr("The first backup isn't finished yet") : s.former ? qsTr("The backup is old")
        : result.isFull ? qsTr("Your files are backed up") : qsTr("Something isn't backed up")
    readonly property string statusText: work === "backup" ? (progress.length && progress[1] > 0 ? qsTr("%1 of %2 files, %3 of %4").arg(progress[0]).arg(progress[1]).arg(extent(progress[2])).arg(extent(progress[3])) : qsTr("Looking for what has changed"))
        : (s.isComplete ? qsTr("Last complete backup: %1.").arg(when(s.isComplete)) + " " : "") + (attached ? qsTr("The drive %1 is plugged in.").arg(s.label) : qsTr("Plug in the drive %1, the rest happens by itself.").arg(s.label))

    Notice { text: page.s.error ? page.problem(page.s.error) : ""; onClosed: Backups.invoke("closeError") }
    Explanation { visible: Backups.loaded && !Backups.available; headline: qsTr("Backups can't be reached right now."); text: qsTr("They are run by the desktop. Sign out and in again.") }

    // --- Enabled
    StatusCard {
        visible: page.is_on
        character: page.work === "backup" ? "redo" : isGreen ? "checkmark" : "disk"
        isGreen: !!page.result.isFull && !page.s.former && page.work !== "backup"
        headline: page.statusHeading; text: page.statusText
        TextButton { visible: page.work === "backup"; text: qsTr("Stop"); onTapped: Backups.invoke("stopPlayback") }
        TextButton { visible: page.work !== "backup" && !!page.s.backupLocation; text: qsTr("Open"); hintLabel: qsTr("Open the backup"); onTapped: Backups.open_up() }
        TextButton { visible: page.work !== "backup" && page.attached; enabled: page.work === ""; text: qsTr("Back up now"); onTapped: Backups.invoke("backUp", [false]) }
    }
    Indicator { visible: ["backup", "recovery", "takeover"].includes(page.work); ratio: page.ratio }
    Notice { kind: "warning"; closable: false; text: page.is_on && page.end && page.work === "" ? page.problem(page.end) : "" }
    Notice {
        kind: "warning"; closable: false
        text: page.is_on && page.work === "" && page.waiting.length ? qsTr("%n file(s) disappeared from the folder %1. Did you delete them on purpose? Until you answer, they stay in the backup.", "", page.waiting[0][1]).arg(page.waiting[0][0]) : ""
        TextButton { enabled: page.attached; text: qsTr("Yes, on purpose"); onTapped: Backups.invoke("backUp", [true]) }
    }
    Group {
        visible: page.is_on && page.faults.length > 0
        label: qsTr("Not backed up")
        Repeater {
            model: Math.min(8, page.faults.length)
            delegate: CardRow {
                required property int index
                readonly property var problems: page.faults[index] ?? ({})
                character: "doc"; label: (problems.path ?? "").split("/").pop(); description: page.proc(problems.reason); value: (problems.path ?? "").split("/").slice(-2, -1)[0] ?? ""
            }
        }
        CardRow { visible: (page.result.faultCount ?? 0) > 8; prominent: false; label: qsTr("and %n more", "", (page.result.faultCount ?? 0) - 8) }
    }

    // --- Disk selection
    Group {
        visible: Backups.available && !page.is_on && page.drives.length > 0
        first: true; label: qsTr("Which drive to back up to")
        Repeater {
            model: page.drives.length
            delegate: CardRow {
                id: disk
                required property int index
                readonly property var d: page.drives[index] ?? ({})
                character: "disk"; label: d.label ?? ""
                description: d.fat ? qsTr("%1. Files over 4 GB don't fit on it, so it can't be used for backups.").arg(page.extent(d.extent ?? 0)) : page.extent(d.extent ?? 0)
                TextButton { visible: !disk.d.fat; enabled: page.work === "" && !!disk.d.uuid; main: true; text: qsTr("Back up here…"); hintLabel: text + ", " + disk.label; onTapped: confirm.reveal(disk.d) }
            }
        }
    }
    Explanation {
        visible: Backups.available && !page.is_on && !page.drives.length
        headline: qsTr("Plug in an external drive.")
        text: qsTr("Your files will be copied to it. If the computer breaks or gets stolen, you'll have them back.")
    }
    Form {
        id: confirm
        property var d: ({})
        function reveal(disk) { d = disk; open_up() }
        headline: qsTr("Back up to %1?").arg(d.label ?? "")
        text: qsTr("What is already on the drive stays there. The backup isn't locked by a password: whoever has the drive can read your files, so keep it in a safe place.")
        confirmButton: qsTr("Back up"); onConfirmed: Backups.invoke("turn_on", [d.id])
    }

    // --- What
    Group {
        visible: Backups.available
        label: qsTr("What is backed up")
        Repeater {
            model: page.folders.length
            delegate: CardRow {
                id: folder
                required property int index
                readonly property var d: page.folders[index] ?? ({})
                character: "folder"; label: d.label ?? ""; description: d.added ? d.path : d.mandatory ? qsTr("Your events are always backed up") : ""
                IconButton { visible: !!folder.d.added; character: "trash"; hintLabel: qsTr("Remove %1 from the list").arg(folder.label); onTapped: Backups.invoke("removeFolder", [folder.d.path]) }
                Switcher { visible: !folder.d.mandatory; anchors.verticalCenter: parent.verticalCenter; hintLabel: folder.label; is_on: !!folder.d.isOn; onToggled: yes => Backups.invoke("setFolder", [folder.d.path, yes]) }
            }
        }
        CardRow {
            prominent: false; label: qsTr("Hidden files, mail and browser passwords aren't backed up.")
            TextButton { text: qsTr("Add a folder…"); onTapped: selection.open() }
        }
    }
    FolderDialog { id: selection; title: qsTr("Choose a folder to back up"); onAccepted: Backups.invoke("addFolder", [decodeURIComponent(selectedFolder.toString().replace(/^file:\/\//, ""))]) }

    // --- Restore
    Group {
        visible: Backups.available && page.drives.length > 0
        label: qsTr("Get files back")
        Repeater {
            model: page.found.length ? 0 : page.drives.length
            delegate: CardRow {
                id: sourceRef
                required property int index
                readonly property var d: page.drives[index] ?? ({})
                character: "disk"; label: d.label ?? ""; description: qsTr("Even a backup from another computer.")
                TextButton { enabled: page.work === ""; text: qsTr("Look for backups"); hintLabel: text + ", " + sourceRef.label; onTapped: Backups.invoke("find", [sourceRef.d.id]) }
            }
        }
        Repeater {
            model: page.found.length
            delegate: CardRow {
                id: foundItem
                required property int index
                readonly property var d: page.found[index] ?? ({})
                character: "screen"; label: d.name ?? ""; description: d.when ? qsTr("From %1").arg(page.when(d.when * 1000)) : qsTr("The backup isn't complete.")
                TextButton { enabled: page.work === "" && (foundItem.d.folders ?? []).length > 0; text: qsTr("Get back…"); hintLabel: text + ", " + foundItem.label; onTapped: restoring.reveal(foundItem.d) }
            }
        }
        CardRow {
            visible: page.work === "recovery"
            character: "redo"; label: qsTr("Getting files back…"); description: page.progress.length ? qsTr("%1 of %2 files").arg(page.progress[0]).arg(page.progress[1]) : ""
            TextButton { text: qsTr("Stop"); onTapped: Backups.invoke("stopPlayback") }
        }
    }
    Notice {
        readonly property var o: page.recovery
        readonly property int isMissing: (o.total ?? 0) - (o.restored ?? 0) - (o.previousOnes ?? 0)
        kind: o.end || isMissing > 0 || o.faultCount > 0 ? "warning" : "success"
        text: o.total === undefined ? "" : [o.end === "Cancelled" ? qsTr("Stopped. You can continue at any time.") : o.end === "Spot" ? qsTr("There isn't enough space on this computer.") : o.end ? page.problem(o.end) : "",
            qsTr("%1 of %2 files are back.").arg(o.restored + o.previousOnes).arg(o.total), o.beside > 0 ? qsTr("%n file(s) had a different file of the same name here, the one from the backup is next to it.", "", o.beside) : "",
            o.faultCount > 0 ? qsTr("Problem with: %1").arg((o.faults ?? []).slice(0, 3).map(z => z.path.split("/").pop()).join(", ")) : ""].filter(t => t).join(" ")
        onClosed: Backups.invoke("closeError")
    }
    Form {
        id: restoring
        property var d: ({})
        function reveal(z) { d = z; const v = {}; for (const p of z.folders) v[p[0]] = true; page.undoButton = v; open_up() }
        headline: qsTr("What to get back?"); text: qsTr("Files you have here now stay as they are. A different file of the same name gets a copy next to it.")
        confirmButton: qsTr("Get back"); canConfirm: Object.values(page.undoButton).some(a => a)
        onConfirmed: Backups.restore(d.path, Object.keys(page.undoButton).filter(k => page.undoButton[k]))
        Column {
            width: parent.width
            Repeater {
                model: (restoring.d.folders ?? []).length
                delegate: SwitcherRow {
                    required property int index
                    readonly property var p: (restoring.d.folders ?? [])[index] ?? ["", ""]
                    width: parent.width; label: p[1]; is_on: !!page.undoButton[p[0]]
                    onChange: yes => page.undoButton = Object.assign({}, page.undoButton, { [p[0]]: yes })
                }
            }
        }
    }
    TakeOver { id: old; visible: Backups.available }
    Group {
        visible: page.is_on
        CardRow { label: qsTr("Stop backing up"); description: qsTr("What is already on the drive stays there."); TextButton { text: qsTr("Turn off…"); onTapped: shutdown.open_up() } }
    }
    Form { id: shutdown; headline: qsTr("Stop backing up?"); text: qsTr("New files won't be copied to %1 any more. If the computer breaks, you'll lose them.").arg(page.s.label ?? ""); confirmButton: qsTr("Turn off"); dangerous: true; onConfirmed: Backups.invoke("turnOff") }
}
