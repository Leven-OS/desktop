// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QList>
#include <QRect>

// Screens placed edge to edge without overlap; `moved` keeps the side where it was dropped
QList<QRect> arranged(QList<QRect> screens, qsizetype moved);
