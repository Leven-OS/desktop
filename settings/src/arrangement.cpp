// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "arrangement.h"
#include <algorithm>
#include <cmath>
#include <limits>

// Sharing an edge with a non-zero length, the pointer can cross there
static bool touching(const QRect &a, const QRect &b)
{
    const bool besideX = a.x() + a.width() == b.x() || b.x() + b.width() == a.x();
    const bool besideY = a.y() + a.height() == b.y() || b.y() + b.height() == a.y();
    const int overlapX = std::min(a.x() + a.width(), b.x() + b.width()) - std::max(a.x(), b.x());
    const int overlapY = std::min(a.y() + a.height(), b.y() + b.height()) - std::max(a.y(), b.y());
    return (besideX && overlapY > 0) || (besideY && overlapX > 0);
}

// Along the shared edge: keeps at least a quarter overlap and sticks to aligned edges and middles
static int alongEdge(int wanted, int size, int start, int length)
{
    const int least = std::min(size, length) / 4;
    const int near = std::min(size, length) / 10;
    for (int aligned : {start, start + length - size, start + (length - size) / 2})
        if (std::abs(wanted - aligned) <= near)
            return aligned;
    return std::clamp(wanted, start - size + least, start + length - least);
}

// Closest free place next to one of the fixed screens
static QPoint beside(const QRect &screen, const QList<QRect> &fixed)
{
    QPoint best = screen.topLeft();
    double distance = std::numeric_limits<double>::max();
    for (const QRect &o : fixed) {
        const int y = alongEdge(screen.y(), screen.height(), o.y(), o.height());
        const int x = alongEdge(screen.x(), screen.width(), o.x(), o.width());
        for (QPoint p : {QPoint(o.x() - screen.width(), y), QPoint(o.x() + o.width(), y), QPoint(x, o.y() - screen.height()), QPoint(x, o.y() + o.height())}) {
            const QRect there(p, screen.size());
            const double d = std::hypot(p.x() - screen.x(), p.y() - screen.y());
            if (d < distance && std::ranges::none_of(fixed, [&](const QRect &f) { return f.intersects(there); })) {
                best = p;
                distance = d;
            }
        }
    }
    return best;
}

QList<QRect> arranged(QList<QRect> screens, qsizetype moved)
{
    if (screens.size() < 2 || moved < 0 || moved >= screens.size())
        return screens;
    QList<QRect> others = screens;
    others.removeAt(moved);
    screens[moved].moveTopLeft(beside(screens[moved], others));
    // Screens left alone by the move come back to the rest
    QList<qsizetype> joined{moved};
    while (joined.size() < screens.size()) {
        qsizetype next = -1;
        for (qsizetype i = 0; i < screens.size(); ++i) {
            if (joined.contains(i))
                continue;
            if (std::ranges::any_of(joined, [&](qsizetype j) { return touching(screens[i], screens[j]); })) {
                next = i;
                break;
            }
        }
        if (next < 0) {
            for (qsizetype i = 0; i < screens.size(); ++i)
                if (!joined.contains(i)) {
                    next = i;
                    break;
                }
            QList<QRect> fixed;
            for (qsizetype j : std::as_const(joined))
                fixed << screens[j];
            screens[next].moveTopLeft(beside(screens[next], fixed));
        }
        joined << next;
    }
    // KWin wants the layout to start at zero
    QPoint corner = screens.first().topLeft();
    for (const QRect &s : std::as_const(screens))
        corner = {std::min(corner.x(), s.x()), std::min(corner.y(), s.y())};
    for (QRect &s : screens)
        s.translate(-corner);
    return screens;
}
