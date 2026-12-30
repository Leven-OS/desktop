// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

SettingsPage {
    id: page
    Component.onCompleted: Sharing.restore()

    Notice {
        closable: false
        text: Sharing.problem === "start" || Sharing.problem === "service" ? qsTr("Connecting to phones couldn't be started. Files won't arrive until it works again.") : Sharing.problem === "removal" ? qsTr("The device couldn't be removed.") : ""
    }
    Group {
        first: true
        SelectionRow {
            width: page.contentBreadth
            character: "share"; label: qsTr("Sharing")
            entries: [{ id: "off", label: qsTr("Off") }, { id: "mine", label: qsTr("My devices") }, { id: "everyone", label: qsTr("Everyone") }]
            picked: Sharing.mode
            description: picked === "everyone" ? qsTr("Anyone on the same network sees this computer and can offer you files with LocalSend. Each time you are asked first. Turns off when you sign out.")
                : picked === "mine" ? qsTr("Photos, files and texts from a connected phone are saved to Downloads and the computer lets you know.") : qsTr("Turned off, nobody can send anything here.")
            onChosenCount: id => Sharing.setMode(id)
        }
    }
    Group {
        visible: Sharing.loaded && Sharing.is_on
        label: qsTr("Connected devices")
        toRight: TextButton { visible: Sharing.devices.length > 0; text: qsTr("Add a phone"); onTapped: addButton.open_up() }
        Explanation { visible: Sharing.devices.length === 0; headline: qsTr("No phone is connected yet."); text: qsTr("Then you can send photos from your phone to this computer with one tap, without a cable.") }
        Item {
            visible: Sharing.devices.length === 0
            width: parent.width; height: firstPhone.height + Tokens.space4
            TextButton { id: firstPhone; x: Tokens.space4; main: true; text: qsTr("Add a phone"); onTapped: addButton.open_up() }
        }
        Repeater {
            model: Sharing.devices.length
            delegate: CardRow {
                id: line
                required property int index
                readonly property var details: Sharing.devices[index] ?? ({})
                character: details.platform === "android" || details.platform === "ios" ? "phone" : "screen"; label: details.name ?? ""
                description: details.household && !details.mine && details.person ? qsTr("%1 · may send files, texts and links").arg(details.person) : qsTr("May send files, texts and links")
                // The server decides who is in the family
                IconButton { visible: !line.details.household; character: "trash"; hintLabel: qsTr("Remove %1").arg(line.label); onTapped: removeButton.reveal(line.details) }
            }
        }
    }
    Group {
        visible: Sharing.loaded && Sharing.is_on
        label: qsTr("Server and computers")
        CardRow {
            readonly property bool je: !!Sharing.household.label
            character: "home"; label: je ? Sharing.household.label : qsTr("Leven Connect server")
            description: je ? qsTr("This computer belongs to %1. The devices of everyone on the server are in the list above.").arg(Sharing.household.person) : qsTr("If you have one at home, all devices of the family connect at once.")
            TextButton { text: parent.parent.je ? qsTr("Disconnect") : qsTr("Connect"); onTapped: Sharing.household.label ? leave.open_up() : byCode.reveal(true) }
        }
        CardRow {
            character: "screen"; label: qsTr("Another computer"); description: qsTr("Connect it with the code it shows.")
            TextButton { text: qsTr("Enter the code"); onTapped: byCode.reveal(false) }
        }
    }

    Form {
        id: leave
        headline: qsTr("Disconnect from %1?").arg(Sharing.household.label ?? ""); text: qsTr("Devices of the family won't be able to send anything here. You can connect again with a new code. Files you already have stay.")
        confirmButton: qsTr("Disconnect"); dangerous: true; onConfirmed: Sharing.leave_now()
    }
    Form {
        id: byCode
        property bool server: true
        property bool waiting: false
        property string proc
        property string destination
        function reveal(s) { server = s; waiting = false; proc = ""; destination = ""; inserted.text = ""; open_up(); inserted.takeFocus() }
        closeItself: false
        headline: destination ? qsTr("Connected: %1").arg(destination) : server ? qsTr("Connect to the server") : qsTr("Connect another computer")
        text: destination ? server ? qsTr("The devices of the family will appear in the list by themselves.") : qsTr("Now you can send files to each other.")
            : server ? qsTr("Open the page of your server, choose Add device next to your name and copy the code.") : qsTr("On the other computer open Settings, Devices, Phone and choose Add a phone, then Can't scan it. Copy the code from there.")
        confirmButton: destination ? qsTr("Done") : waiting ? qsTr("Connecting…") : qsTr("Connect")
        cancelButton: destination ? "" : qsTr("Cancel")
        canConfirm: destination !== "" || (!waiting && inserted.text.trim() !== "")
        onConfirmed: { if (destination) return closeUp(); waiting = true; proc = ""; Sharing.attachCode(inserted.text) }
        Connections {
            target: Sharing
            enabled: byCode.visible
            function onCodeAccepted(name) { byCode.waiting = false; byCode.destination = name }
            function onCodeRejected(proc) { byCode.waiting = false; byCode.proc = proc; inserted.takeFocus() }
        }
        Column {
            visible: byCode.destination === ""
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space2
            Field { id: inserted; width: parent.width; hint: qsTr("Code"); enabled: !byCode.waiting; onConfirmed: byCode.confirm(); onCancelled: byCode.closeUp() }
            TextLabel {
                visible: byCode.proc !== ""; width: parent.width; wrapMode: Text.WordWrap; color: Tokens.error
                Accessible.role: Accessible.AlertMessage; Accessible.name: text
                text: ({ code: qsTr("This isn't a Leven Connect code. Copy the whole code again."), is_not_valid: qsTr("The code was already used or has expired. Create a new one."),
                         unavailable: byCode.server ? qsTr("The server doesn't answer. Is it turned on and is this computer on the same network?") : qsTr("The other computer doesn't answer. Is it turned on and on the same network?") })[byCode.proc] ?? qsTr("It couldn't be connected. Try it again.")
            }
        }
    }
    Form {
        id: removeButton
        property var co: ({})
        function reveal(u) { co = u; open_up() }
        headline: qsTr("Remove %1?").arg(co.name ?? ""); text: qsTr("It won't be able to send anything here until you add it again. Files you already have stay.")
        confirmButton: qsTr("Remove"); dangerous: true; onConfirmed: Sharing.remove(co.id)
    }
    Form {
        id: addButton
        property string step: "app"
        property bool manual: false
        property string who
        readonly property bool draw: step !== "done" && !manual
        closeItself: false
        onOpened: { step = "app"; manual = false; Sharing.requestCode() }
        headline: step === "app" ? qsTr("Get the app on your phone") : step === "connect" ? qsTr("Connect the phone") : qsTr("Connected: %1").arg(who)
        text: step === "app" ? qsTr("Point your phone's camera at the code. A page with the Leven Connect app opens. So far it's only for Android.")
            : step === "connect" ? manual ? qsTr("Copy the code and send it to your phone, for example in a message to yourself. Paste it in the app under “Enter code”. It works only once and for 15 minutes.") : qsTr("In the app choose “Enter code”, then “Scan QR code”, and point the phone here. Both have to be on the same Wi-Fi.")
            : qsTr("Try it: in the phone open a photo, tap Share and choose this computer. It will be saved to Downloads.")
        confirmButton: step === "app" ? qsTr("I have the app") : step === "done" ? qsTr("Done") : ""
        cancelButton: step === "done" ? "" : qsTr("Cancel")
        onConfirmed: step === "app" ? step = "connect" : closeUp()
        Connections { target: Sharing; function onIs_attached(name) { if (addButton.visible) { addButton.who = name; addButton.step = "done" } } }
        QrCode {
            visible: addButton.draw
            width: Math.max(150, Math.min(232, addButton.height - 270))
            anchors.horizontalCenter: parent.horizontalCenter
            code: (addButton.step === "app" ? Sharing.code.app : Sharing.code.connection) ?? null
            hintLabel: addButton.step === "app" ? qsTr("Code with the page of the app") : qsTr("Code for connecting")
        }
        TextButton {
            visible: addButton.step === "connect" && addButton.manual
            anchors.horizontalCenter: parent.horizontalCenter
            main: true; enabled: !!Sharing.code.text
            text: copied.running ? qsTr("Copied") : qsTr("Copy the code")
            onTapped: { Sharing.copyCode(); copied.restart() }
            Timer { id: copied; interval: 2500 }
        }
        Item { width: 1; height: Tokens.space3; visible: manualButton.visible }
        TextButton {
            id: manualButton
            visible: addButton.step === "connect"
            anchors.horizontalCenter: parent.horizontalCenter
            text: addButton.manual ? qsTr("Show the picture") : qsTr("Can't scan it")
            onTapped: addButton.manual = !addButton.manual
        }
    }
}
