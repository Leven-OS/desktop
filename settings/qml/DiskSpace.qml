// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

// What takes up space and what can be safely cleaned
Column {
    id: spot
    readonly property var chars: ({ folder: "folder", others: "home", dismissed: "settings" })
    function extent(b) { return b < 0 ? qsTr("Counting…") : b < 1000 ? "0 kB" : Qt.locale().formattedDataSize(b, b < 1e9 ? 0 : 1, Locale.DataSizeSIFormat) }
    Component.onCompleted: Cleanup.compute()
    Component.onDestruction: Cleanup.cease()
    Connections { target: Cleanup; function onCleanedUp() { Computer.restore() } }

    Notice { text: Cleanup.error; onClosed: Cleanup.closeError() }
    Group {
        first: true; label: qsTr("Can be cleaned up")
        CardRow {
            character: "trash"; label: qsTr("Trash"); description: Cleanup.trash === 0 ? qsTr("Empty") : spot.extent(Cleanup.trash)
            TextButton { visible: Cleanup.trash > 0; text: qsTr("Look inside"); onTapped: Cleanup.openTrash() }
            TextButton { enabled: Cleanup.trash > 0 && !Cleanup.cleaningUp; text: qsTr("Empty trash…"); onTapped: emptyTrashButton.open_up() }
        }
        CardRow {
            character: "picture"; label: qsTr("Previews of pictures and videos"); description: Cleanup.previews === 0 ? qsTr("Empty") : qsTr("%1. They are made again when needed.").arg(spot.extent(Cleanup.previews))
            TextButton { enabled: Cleanup.previews > 0 && !Cleanup.cleaningUp; text: qsTr("Delete previews"); onTapped: Cleanup.erasePreviews() }
        }
    }
    Group {
        label: qsTr("Your files")
        Repeater {
            model: Cleanup.folders.length
            delegate: CardRow {
                required property int index
                readonly property var details: Cleanup.folders[index] ?? ({})
                character: spot.chars[details.kind] ?? ""
                label: details.kind === "others" ? qsTr("Everything else in your folder") : details.kind === "dismissed" ? qsTr("Data and settings of programs") : details.label ?? ""
                description: details.kind === "dismissed" ? qsTr("Mail, browser and others. The programs look after it themselves.") : ""
                value: spot.extent(details.extent ?? -1)
                further: !!details.path
                onTapped: Cleanup.open_up(details.path)
            }
        }
    }
    Explanation { headline: qsTr("What to do when there is little space?"); text: qsTr("Start with downloads and videos, they tend to be the biggest. Move them to an external drive or delete them in Files.") }
    Form {
        id: emptyTrashButton
        headline: qsTr("Empty the trash?"); text: qsTr("The files in it will be gone for good, even those in the trash on plugged-in drives. It can't be undone.")
        confirmButton: qsTr("Empty trash"); dangerous: true; onConfirmed: Cleanup.emptyTrash()
    }
}
