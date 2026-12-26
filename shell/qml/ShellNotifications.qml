// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.notificationmanager as Management

// Notifications from all apps; KDE library receives and lists, we do look and behavior
Item {
    readonly property alias newer: newer
    readonly property alias history: history
    readonly property alias work: work
    Management.Settings { id: rules; live: true }
    // When the muted list last changed; older notifications are not new after unmuting
    property double mutedChange: 0
    readonly property string muting: (rules.popupBlacklistedApplications || []).join("\n")
    // Time must be set before unmuted notifications return to the model
    onMutingChanged: { mutedChange = Date.now(); newer.blacklistedDesktopEntries = rules.popupBlacklistedApplications }
    function silence(id) {
        rules.setApplicationBehavior(id, rules.applicationBehavior(id) & ~(Management.Settings.ShowPopups | Management.Settings.ShowInHistory))
        rules.save()
    }
    function recognize(id) { if (id && !rules.knownApplications.includes(id)) { rules.registerKnownApplication(id); rules.save() } }
    Management.Notifications {
        id: newer
        blacklistedNotifyRcNames: rules.popupBlacklistedServices
        limit: 10
        showExpired: false; showDismissed: false; showNotifications: true; showJobs: false
        sortMode: Management.Notifications.SortByDate; sortOrder: Qt.AscendingOrder
        groupMode: Management.Notifications.GroupDisabled
        urgencies: Management.Notifications.LowUrgency | Management.Notifications.NormalUrgency | Management.Notifications.CriticalUrgency
    }
    Management.Notifications {
        id: work
        showExpired: false; showDismissed: false; showNotifications: false; showJobs: true
        sortMode: Management.Notifications.SortByDate; sortOrder: Qt.AscendingOrder
        groupMode: Management.Notifications.GroupDisabled
    }
    Management.Notifications {
        id: history
        // KDE hides unidentified programs (@other) from history, keep them
        blacklistedDesktopEntries: (rules.historyBlacklistedApplications || []).filter(a => a !== "@other")
        blacklistedNotifyRcNames: rules.historyBlacklistedServices
        showExpired: true; showDismissed: true; showNotifications: true; showJobs: true
        sortMode: Management.Notifications.SortByDate; sortOrder: Qt.DescendingOrder
        groupMode: Management.Notifications.GroupDisabled
        urgencies: Management.Notifications.LowUrgency | Management.Notifications.NormalUrgency | Management.Notifications.CriticalUrgency
    }
}
