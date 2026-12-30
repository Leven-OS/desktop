// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design

SettingsPage {
    id: page
    canRestoreLook: false
    parts: ({ more: qsTr("More options") })
    Loader { id: loadingResult; source: "SoundSettings.qml" }
    readonly property var sound: loadingResult.item
    Loader { id: microphoneResult; source: "MicrophoneLevel.qml" }
    readonly property var microphone: microphoneResult.item

    Column {
        visible: page.cast === ""; width: parent.width
        Group {
            first: true
            SliderRow {
                width: page.contentBreadth
                enabled: page.sound !== null && page.sound.output !== null
                opacity: enabled ? 1 : 0.45
                label: qsTr("Volume")
                character: "sound"; description: page.sound && page.sound.output ? page.sound.output.description : qsTr("No sound device was found.")
                valueText: page.sound && page.sound.isMuted ? qsTr("Muted") : qsTr("%1 %").arg(page.sound ? page.sound.loudness : 0)
                sliderBar { withoutDefault: true; step: 2; value: page.sound ? page.sound.loudness : 0 }
                onChange: h => page.sound.apply(h)
            }
        }
        Group {
            label: qsTr("Sound output")
            SoundOutputs { width: page.contentBreadth; sound: page.sound }
        }
        Group {
            visible: !!apps.item && apps.item.count > 0
            label: qsTr("Apps playing now")
            Loader { id: apps; width: page.contentBreadth; source: "AppVolumes.qml" }
        }
        Group {
            label: qsTr("Microphone")
            SliderRow {
                width: page.contentBreadth
                enabled: page.microphone !== null && page.microphone.output !== null
                opacity: enabled ? 1 : 0.45
                label: qsTr("Input level")
                character: "microphone"; description: page.microphone && page.microphone.output ? page.microphone.output.description : qsTr("No microphone was found.")
                valueText: !enabled ? "" : page.microphone.isMuted ? qsTr("Muted") : qsTr("%1 %").arg(page.microphone.loudness)
                sliderBar { withoutDefault: true; step: 2; value: page.microphone ? page.microphone.loudness : 0 }
                onChange: h => page.microphone.apply(h)
            }
            CardRow {
                visible: !!page.microphone && page.microphone.output !== null
                label: qsTr("Input level meter"); description: qsTr("Speak into the microphone to test it.")
                Indicator { width: Math.min(180, page.contentBreadth * 0.35); anchors.verticalCenter: parent.verticalCenter; ratio: page.microphone ? page.microphone.level : 0 }
            }
            SoundOutputs { visible: !!page.microphone && page.microphone.output !== null; width: page.contentBreadth; sound: page.microphone }
        }
        Group {
            visible: kdeMore.shown.length > 0
            CardRow {
                label: qsTr("More options"); description: qsTr("Audio profiles and ports"); further: true
                value: qsTr("Default")
                onTapped: page.cast = "more"
            }
        }
    }
    Column {
        visible: page.cast === "more"; width: parent.width
        KdeLinks {
            id: kdeMore
            first: true
            links: [
                { id: "kcm_pulseaudio", label: qsTr("Audio profiles and ports"), description: qsTr("Switch HDMI, headset and speaker profiles.") },
            ]
        }
    }
}
