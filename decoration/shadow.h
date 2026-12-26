// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <KDecoration3/DecorationShadow>
#include <memory>

// Shadow shared by all windows with the same corners
std::shared_ptr<KDecoration3::DecorationShadow> windowShadow(int corner, QRgb tint, bool is_active);
