// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs
import Design
import SettingsApp.Core

// Files from the old computer: used by the Backups page and by the first run
Column {
    id: old
    // Alone on a page, so it needs no heading of its own
    property bool first: false
    width: parent ? parent.width : 0
    readonly property var s: Backups.status
    readonly property string work: s.work ?? ""
    readonly property var progress: s.progress ?? []
    readonly property var takeover: s.takeover ?? ({})
    readonly property var overview: s.overview ?? ({})
    onOverviewChanged: if (overview.pieces && !prior.visible) prior.reveal(overview)
    function extent(b) { return b > 0 && b < 1000 ? "1 kB" : Qt.locale().formattedDataSize(b, 0, Locale.DataSizeSIFormat) }
    function problem(k) {
        return { Spot: qsTr("The drive is full. Nothing on it was deleted. You can make room in the folder Starší verze on the drive."), ReadOnly: qsTr("The drive is open for reading only. If you use it with Windows, plug it in there and remove it safely."),
            DiskGone: qsTr("The drive got disconnected. Plug it in again."), IsMissing: qsTr("Your backup isn't on the drive any more. Choose the drive again and a new one will be made."), IsRunning: qsTr("Another backup is running. Try again in a moment."),
            ForeignBackup: qsTr("Your backup isn't on the drive any more. Choose the drive again and a new one will be made."), Access: qsTr("This computer isn't allowed to write to the drive."), NoBackup: qsTr("There is no backup on this drive."),
            NothingThere: qsTr("There are no files in this folder."), OverlayLayer: qsTr("This folder overlaps with one that is already in the list."), SaveDialog: qsTr("The settings couldn't be saved. The disk may be full.") }[k] ?? qsTr("The drive reported an error. Plug it in again and try once more.")
    }

    Group {
        first: old.first
        label: old.first ? "" : qsTr("From an old computer")
        CardRow {
            character: "folder"; label: qsTr("Take over files from Windows")
            description: old.work === "takeover" ? old.progress.length ? qsTr("%1 of %2 files").arg(old.progress[0]).arg(old.progress[1]) : "" : old.work === "browsing" ? qsTr("Looking what is in the folder…") : qsTr("Copy your folder to an external drive in Windows and choose it here.")
            TextButton { visible: old.work === "takeover"; text: qsTr("Stop"); onTapped: Backups.invoke("stopPlayback") }
            TextButton { visible: old.work !== "takeover"; text: qsTr("How to do it"); onTapped: usageHelp.open_up() }
            TextButton { visible: old.work !== "takeover"; enabled: old.work === ""; text: qsTr("Choose a folder…"); onTapped: pickOld.open() }
        }
    }
    Notice {
        readonly property var v: old.takeover
        readonly property int je: (v.takenOver ?? 0) + (v.previousOnes ?? 0)
        readonly property bool everything: !v.end && !v.missing && je === v.total
        kind: everything ? "success" : "warning"
        text: v.end === undefined ? "" : v.end === "Spot" ? qsTr("There isn't enough space on this computer, about %1 more is needed. Choose fewer folders or free some space.").arg(old.extent(v.isMissing ?? 0))
            : [v.end === "Cancelled" ? qsTr("Stopped. Choose the same folder again to continue.") : v.end ? old.problem(v.end) : "", qsTr("%1 of %2 files are here.").arg(je).arg(v.total),
               v.beside > 0 ? qsTr("%n file(s) had a different file of the same name here, the one from the old computer is next to it.", "", v.beside) : "", everything ? "" : qsTr("Don't erase the old computer yet, something is missing.")].filter(t => t).join(" ")
        onClosed: Backups.invoke("closeError")
        TextButton { visible: !!old.takeover.list; text: qsTr("What is missing"); onTapped: Backups.openFile(old.takeover.list) }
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
        confirmButton: qsTr("Take over %1").arg(old.extent(chosen.reduce((s, k) => s + k.byteCount, 0))); canConfirm: chosen.length > 0
        onConfirmed: Backups.take_over(chosen.map(k => k.origin))
        ListView {
            width: parent.width; height: Math.min(contentHeight, 360); clip: true; boundsBehavior: Flickable.StopAtBounds
            model: (prior.d.pieces ?? []).length
            delegate: SwitcherRow {
                required property int index
                readonly property var k: (prior.d.pieces ?? [])[index] ?? ({})
                width: ListView.view.width; label: k.label ?? ""; description: qsTr("%n file(s), %1, to %2", "", k.fileCount ?? 0).arg(old.extent(k.byteCount ?? 0)).arg((k.homeTarget ?? "").split("/").join(" › "))
                is_on: !!prior.toTake[k.origin]; onChange: yes => prior.toTake = Object.assign({}, prior.toTake, { [k.origin]: yes })
            }
        }
    }
}
