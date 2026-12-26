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
    readonly property var overview: s.overview ?? ({})
    readonly property var takeover: s.takeover ?? ({})
    onOverviewChanged: if (overview.pieces && !prior.visible) prior.reveal(overview)
    property var undoButton: ({})

    function when(t) { return new Date(t).toLocaleString(Qt.locale(), Locale.ShortFormat) }
    function extent(b) { return b > 0 && b < 1000 ? "1 kB" : Qt.locale().formattedDataSize(b, 0, Locale.DataSizeSIFormat) }
    function proc(d) {
        return { Access: qsTr("It can't be read."), ChangedDuring: qsTr("A program was just writing to it."), LinkItem: qsTr("A link to another place, only the place itself can be backed up."),
            OtherDisk: qsTr("It is on another drive."), LongTitle: qsTr("The name is too long for the drive."), Special: qsTr("Not an ordinary file."),
            RootMissing: qsTr("The folder is empty or missing. The backup keeps its files."), Big: qsTr("Too big for the drive."), BrokenOne: qsTr("The copy on the drive is damaged.") }[d] ?? qsTr("It couldn't be saved.")
    }
    function problem(k) {
        return { Spot: qsTr("The drive is full. Nothing on it was deleted. You can make room in the folder Starší verze on the drive."), ReadOnly: qsTr("The drive is open for reading only. If you use it with Windows, plug it in there and remove it safely."),
            DiskGone: qsTr("The drive got disconnected. Plug it in again."), IsMissing: qsTr("Your backup isn't on the drive any more. Choose the drive again and a new one will be made."), IsRunning: qsTr("Another backup is running. Try again in a moment."),
            ForeignBackup: qsTr("Your backup isn't on the drive any more. Choose the drive again and a new one will be made."), Access: qsTr("This computer isn't allowed to write to the drive."), NoBackup: qsTr("There is no backup on this drive."),
            NothingThere: qsTr("There are no files in this folder."), OverlayLayer: qsTr("This folder overlaps with one that is already in the list."), SaveDialog: qsTr("The settings couldn't be saved. The disk may be full.") }[k] ?? qsTr("The drive reported an error. Plug it in again and try once more.")
    }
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
    // --- From the old computer
    Group {
        visible: Backups.available
        label: qsTr("From an old computer")
        CardRow {
            character: "folder"; label: qsTr("Take over files from Windows")
            description: page.work === "takeover" ? page.progress.length ? qsTr("%1 of %2 files").arg(page.progress[0]).arg(page.progress[1]) : "" : page.work === "browsing" ? qsTr("Looking what is in the folder…") : qsTr("Copy your folder to an external drive in Windows and choose it here.")
            TextButton { visible: page.work === "takeover"; text: qsTr("Stop"); onTapped: Backups.invoke("stopPlayback") }
            TextButton { visible: page.work !== "takeover"; text: qsTr("How to do it"); onTapped: usageHelp.open_up() }
            TextButton { visible: page.work !== "takeover"; enabled: page.work === ""; text: qsTr("Choose a folder…"); onTapped: pickOld.open() }
        }
    }
    Notice {
        readonly property var v: page.takeover
        readonly property int je: (v.takenOver ?? 0) + (v.previousOnes ?? 0)
        readonly property bool everything: !v.end && !v.missing && je === v.total
        kind: everything ? "success" : "warning"
        text: v.end === undefined ? "" : v.end === "Spot" ? qsTr("There isn't enough space on this computer, about %1 more is needed. Choose fewer folders or free some space.").arg(page.extent(v.isMissing ?? 0))
            : [v.end === "Cancelled" ? qsTr("Stopped. Choose the same folder again to continue.") : v.end ? page.problem(v.end) : "", qsTr("%1 of %2 files are here.").arg(je).arg(v.total),
               v.beside > 0 ? qsTr("%n file(s) had a different file of the same name here, the one from the old computer is next to it.", "", v.beside) : "", everything ? "" : qsTr("Don't erase the old computer yet, something is missing.")].filter(t => t).join(" ")
        onClosed: Backups.invoke("closeError")
        TextButton { visible: !!page.takeover.list; text: qsTr("What is missing"); onTapped: Backups.openFile(page.takeover.list) }
    }
    FolderDialog { id: pickOld; title: qsTr("Choose the folder from the old computer"); onAccepted: Backups.invoke("browse", [decodeURIComponent(selectedFolder.toString().replace(/^file:\/\//, ""))]) }
    Form {
        id: usageHelp
        headline: qsTr("How to bring files from Windows"); confirmButton: qsTr("Got it"); cancelButton: ""
        text: qsTr("1. In Windows, plug in an external drive.\n2. If you use OneDrive, right-click its folders and choose Always keep on this device. Wait until everything is downloaded.\n3. Open drive C, the folder Users, and copy the folder with your name to the external drive.\n4. Plug the drive in here and choose that folder.\n\nPasswords and programs can't be brought over. If your browser in Windows is signed in with sync turned on, sign in here too and your bookmarks and passwords will come by themselves.")
    }
    Form {
        id: prior
        property var d: ({})
        property var toTake: ({})
        readonly property var chosen: (d.pieces ?? []).filter(k => toTake[k.origin])
        function reveal(p) { d = p; const v = {}; for (const k of p.pieces) v[k.origin] = true; toTake = v; open_up() }
        breadth: 560
        headline: qsTr("What to take over?")
        text: [qsTr("Files you have here now stay as they are."), d.appdata ? qsTr("The folder AppData is left out, it only has the insides of programs.") : "", d.faultCount > 0 ? qsTr("Something in the folder can't be read, you'll get a list at the end.") : ""].filter(t => t).join(" ")
        confirmButton: qsTr("Take over %1").arg(page.extent(chosen.reduce((s, k) => s + k.byteCount, 0))); canConfirm: chosen.length > 0
        onConfirmed: Backups.take_over(chosen.map(k => k.origin))
        ListView {
            width: parent.width; height: Math.min(contentHeight, 360); clip: true; boundsBehavior: Flickable.StopAtBounds
            model: (prior.d.pieces ?? []).length
            delegate: SwitcherRow {
                required property int index
                readonly property var k: (prior.d.pieces ?? [])[index] ?? ({})
                width: ListView.view.width; label: k.label ?? ""; description: qsTr("%n file(s), %1, to %2", "", k.fileCount ?? 0).arg(page.extent(k.byteCount ?? 0)).arg((k.homeTarget ?? "").split("/").join(" › "))
                is_on: !!prior.toTake[k.origin]; onChange: yes => prior.toTake = Object.assign({}, prior.toTake, { [k.origin]: yes })
            }
        }
    }
    Group {
        visible: page.is_on
        CardRow { label: qsTr("Stop backing up"); description: qsTr("What is already on the drive stays there."); TextButton { text: qsTr("Turn off…"); onTapped: shutdown.open_up() } }
    }
    Form { id: shutdown; headline: qsTr("Stop backing up?"); text: qsTr("New files won't be copied to %1 any more. If the computer breaks, you'll lose them.").arg(page.s.label ?? ""); confirmButton: qsTr("Turn off"); dangerous: true; onConfirmed: Backups.invoke("turnOff") }
}
