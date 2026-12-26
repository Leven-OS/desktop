// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import org.kde.plasma.private.sessions as R

// Logout, sleep and shutdown; apps with unsaved work may stop it
R.SessionManagement {
    function turnOffNow() { requestShutdown(R.SessionManagement.Skip) }
    function reboot() { requestReboot(R.SessionManagement.Skip) }
    function signOut() { requestLogout(R.SessionManagement.Skip) }
}
