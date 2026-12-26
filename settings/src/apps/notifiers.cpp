// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "notifiers.h"
#include <KService>
#include <QCollator>
#include <algorithm>

using namespace Qt::StringLiterals;

QVariantList Notifiers::description(const QStringList &ids)
{
    QVariantList v;
    for (const auto &id : ids)
        if (const auto s = KService::serviceByDesktopName(id); s && !s->noDisplay())
            v << QVariantMap{{u"id"_s, id}, {u"label"_s, s->name()}, {u"icon"_s, s->icon()}};
    const QCollator c;
    std::sort(v.begin(), v.end(), [&c](const QVariant &a, const QVariant &b) { return c.compare(a.toMap()[u"label"_s].toString(), b.toMap()[u"label"_s].toString()) < 0; });
    return v;
}
