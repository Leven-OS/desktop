// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.notificationmanager as Management

// Which apps may send notifications; rules are kept by the KDE library
Management.Settings {
    id: rules
    live: true
    function allowed(id) { return !popupBlacklistedApplications.includes(id) }
    function apply(id, yes) {
        const everything = Management.Settings.ShowPopups | Management.Settings.ShowInHistory
        setApplicationBehavior(id, yes ? applicationBehavior(id) | everything : applicationBehavior(id) & ~everything)
        save()
    }
}
