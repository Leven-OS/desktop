// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

SettingsPage {
    id: page
    Component.onCompleted: Privacy.compute()
    Loader { id: loadingResult; source: "MicrophoneSettings.qml" }
    readonly property var microphone: loadingResult.item
    readonly property var kinds: [["camera", qsTr("Camera")], ["place", qsTr("Location")], ["shot", qsTr("Pictures of the screen")]]
    readonly property bool nobody: kinds.every(d => !(Privacy.grant[d[0]] ?? []).length)

    Notice { text: Privacy.error; onClosed: Privacy.closeError() }
    Group {
        first: true; label: qsTr("Right now")
        SwitcherRow {
            width: page.contentBreadth
            readonly property var who: page.microphone ? page.microphone.listeners : []
            // Not by "enabled", that would also disable an open question
            readonly property bool je: page.microphone !== null && page.microphone.je
            enabled: je; opacity: je ? 1 : 0.45
            character: is_on || !je ? "microphone" : "noMicrophone"
            label: qsTr("Microphone")
            description: !je ? qsTr("No microphone is connected.") : !is_on ? qsTr("Turned off for all programs.") : who.length ? qsTr("Listening now: %1").arg(who.join(", ")) : qsTr("Nobody is listening.")
            is_on: page.microphone !== null && page.microphone.turnedOn; onChange: yes => page.microphone.apply(yes)
        }
        CardRow {
            character: "camera"
            label: qsTr("Camera")
            description: !Privacy.hasCamera ? qsTr("No camera is connected.") : Privacy.camera.length ? qsTr("Watching now: %1").arg(Privacy.camera.join(", ")) : qsTr("Nobody is watching.")
            opacity: Privacy.hasCamera ? 1 : 0.45
        }
    }
    Repeater {
        model: page.kinds
        delegate: Group {
            id: kind
            required property var modelData
            readonly property var who: Privacy.grant[modelData[0]] ?? []
            visible: who.length > 0
            label: qsTr("%1: who has access").arg(modelData[1])
            Repeater {
                model: kind.who.length
                delegate: CardRow {
                    id: line
                    required property int index
                    readonly property var details: kind.who[index] ?? ({})
                    icon: details.icon ?? ""; label: details.label ?? ""
                    TextButton { text: qsTr("Ask again"); hintLabel: text + ", " + line.label; onTapped: Privacy.forget(kind.modelData[0], line.details.id) }
                    Switcher { anchors.verticalCenter: parent.verticalCenter; hintLabel: line.label; is_on: !!line.details.allowed; onToggled: yes => Privacy.apply(kind.modelData[0], line.details.id, yes) }
                }
            }
        }
    }
    Explanation {
        visible: Privacy.loaded
        headline: page.nobody ? qsTr("No app has asked for the camera or your location yet.") : qsTr("Not every program asks.")
        text: qsTr("Apps from Flathub have to ask first and you can change your answer here. Programs installed as part of the system don't ask, so install only the ones you trust.")
    }
    Group {
        label: qsTr("History")
        SwitcherRow {
            width: page.contentBreadth
            label: qsTr("Remember opened files"); description: qsTr("Programs then offer them when opening and saving. The list stays on this computer, turning this off deletes it.")
            is_on: Privacy.remembering; onChange: yes => Privacy.setRemembering(yes)
        }
        CardRow {
            label: qsTr("List of opened files"); description: Privacy.fileCount ? qsTr("%n file(s)", "", Privacy.fileCount) : qsTr("Empty")
            TextButton { text: qsTr("Clear…"); enabled: Privacy.fileCount > 0; onTapped: clear.open_up() }
        }
    }
    Group {
        label: qsTr("Search")
        SwitcherRow {
            width: page.contentBreadth
            label: qsTr("Search inside documents"); description: qsTr("The menu then finds a document by its text. Nothing leaves this computer, turning this off deletes what was read.")
            is_on: Privacy.readsDocuments; onChange: yes => Privacy.setReading(yes)
        }
    }
    Form {
        id: clear
        headline: qsTr("Clear the list of opened files?"); text: qsTr("The files themselves stay where they are. The list can't be brought back.")
        confirmButton: qsTr("Clear"); dangerous: true; onConfirmed: Privacy.clearHistory()
    }
}
