// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design

SettingsPage {
    id: page
    canRestoreLook: false
    Loader { id: loadingResult; source: "SoundSettings.qml" }
    readonly property var sound: loadingResult.item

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
}
