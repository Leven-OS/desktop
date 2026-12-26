// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class Settings;

// Passes theme and color to third-party apps through KDE shared settings
namespace AppColors {
void handOver(const Settings &settings);
}
