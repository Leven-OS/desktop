// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.plasma.private.sessions as S

// Logging in another user; this session stays running and locked
Item {
    readonly property bool supported: session.canStartNewSession
    function toggle() { session.startNewSession(false) }
    S.SessionsModel { id: session }
}
