// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.plasma.private.mpris as Mpris

// What is playing now, from any app (MPRIS)
Item {
    id: media
    readonly property var p: model.currentPlayer
    readonly property bool je: p !== null && p !== undefined && p.track !== "" && p.playbackStatus > Mpris.PlaybackStatus.Stopped
    readonly property bool isPlaying: je && p.playbackStatus === Mpris.PlaybackStatus.Playing
    readonly property string artistName: je ? (p.artist || p.album || p.identity) : ""
    function time(us) {
        const s = Math.max(0, Math.floor(us / 1000000)), h = Math.floor(s / 3600), m = Math.floor(s / 60) % 60
        return (h ? h + ":" + String(m).padStart(2, "0") : m) + ":" + String(s % 60).padStart(2, "0")
    }
    Mpris.Mpris2Model { id: model }
}
