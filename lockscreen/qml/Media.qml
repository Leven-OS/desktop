// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.plasma.private.mpris as Mpris

// What is playing, as in the shell; the lock is a separate program
Item {
    readonly property var p: model.currentPlayer
    readonly property bool je: p !== null && p !== undefined && p.track !== "" && p.playbackStatus > Mpris.PlaybackStatus.Stopped
    readonly property bool isPlaying: je && p.playbackStatus === Mpris.PlaybackStatus.Playing
    readonly property string artistName: je ? (p.artist || p.album || p.identity) : ""
    Mpris.Mpris2Model { id: model }
}
