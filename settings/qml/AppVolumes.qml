// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import org.kde.plasma.private.volume as Pulse

// Volume of each app that is playing right now
Column {
    id: list
    readonly property int count: lines.count
    Repeater {
        id: lines
        model: Pulse.SinkInputModel {}
        delegate: SliderRow {
            required property var model
            readonly property var object: model.PulseObject
            visible: !object.virtualStream
            width: list.width
            label: object.client ? object.client.name : object.name
            character: "sound"
            valueText: object.muted ? qsTr("Muted") : qsTr("%1 %").arg(sliderBar.value)
            sliderBar { withoutDefault: true; step: 2; value: Math.min(100, Math.round(object.volume / Pulse.PulseAudio.NormalVolume * 100)) }
            onChange: h => {
                if (object.muted && h > 0) object.muted = false
                object.volume = Math.round(h / 100 * Pulse.PulseAudio.NormalVolume)
            }
        }
    }
}
