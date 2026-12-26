// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QString>
#include <QStringList>

// Accent-insensitive search with one typo; lower = better match, -1 = none
namespace Searching {
QString simplify(const QString &text);
int matching(const QString &query, const QString &name, const QStringList &following = {});
}
