// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "printing.h"
#include <QRegularExpression>

using namespace Qt::StringLiterals;

// IPP printer-state-reasons, most severe first; -error/-warning/-report suffixes are ignored
static QString problem(const QString &reasons)
{
    static const QList<std::pair<QString, QString>> kinds{{u"media-jam"_s, u"jammed"_s}, {u"media-empty"_s, u"paperApp"_s}, {u"media-needed"_s, u"paperApp"_s}, {u"cover-open"_s, u"cover"_s}, {u"door-open"_s, u"cover"_s},
        {u"toner-empty"_s, u"tint"_s}, {u"marker-supply-empty"_s, u"tint"_s}, {u"offline"_s, u"notResponding"_s}, {u"connecting-to-device"_s, u"notResponding"_s}, {u"timed-out"_s, u"notResponding"_s}, {u"shutdown"_s, u"notResponding"_s},
        {u"toner-low"_s, u"runningLow"_s}, {u"marker-supply-low"_s, u"runningLow"_s}, {u"media-low"_s, u"paperRunningLow"_s}};
    for (const auto &[key, kind] : kinds)
        if (reasons.contains(key))
            return kind;
    return {};
}

QVariantList Printing::printers(const QString &found, const QString &statuses)
{
    static const QRegularExpression statusRow(u"^printer (\\S+) (is idle|is holding new jobs|now printing|disabled since)"_s);
    QMap<QString, QVariantMap> known;
    QString ted;
    for (const QString &r : statuses.split(u'\n')) {
        if (const auto m = statusRow.match(r); m.hasMatch()) {
            ted = m.captured(1);
            known[ted][u"status"_s] = m.captured(2).startsWith(u"now"_s) ? u"isPrinting"_s : m.captured(2).startsWith(u"disabled"_s) ? u"isStalled"_s : u"waiting"_s;
        } else if (const QString t = r.trimmed(); !ted.isEmpty() && r.startsWith(u'\t')) {
            const auto value = [&t](const QString &key) { return t.startsWith(key) ? t.mid(key.size()).trimmed() : QString(); };
            if (const QString h = value(u"Description:"_s); !h.isEmpty())
                known[ted][u"label"_s] = h;
            else if (const QString h = value(u"Location:"_s); !h.isEmpty())
                known[ted][u"spot"_s] = h;
            else if (const QString h = value(u"Alerts:"_s); !h.isEmpty())
                known[ted][u"problem"_s] = problem(h);
        }
    }
    QVariantList v;
    for (const QString &r : found.split(u'\n', Qt::SkipEmptyParts)) {
        const QString id = r.section(u' ', 0, 0);
        // A printer only found on the network has no queue yet, so no state
        QVariantMap t{{u"id"_s, id}, {u"label"_s, QString(id).replace(u'_', u' ')}, {u"spot"_s, QString()}, {u"status"_s, u"waiting"_s}, {u"problem"_s, QString()}};
        t.insert(known.value(id));
        v << t;
    }
    return v;
}

QString Printing::defaults(const QString &listing)
{
    static const QRegularExpression expression(u"^system default destination: (\\S+)"_s, QRegularExpression::MultilineOption);
    return expression.match(listing).captured(1);
}

QVariantList Printing::queue(const QString &listing)
{
    static const QRegularExpression expression(u"^((\\S+)-(\\d+))\\s+(\\S+)\\s+(\\d+)\\s"_s, QRegularExpression::MultilineOption);
    QVariantList v;
    for (auto it = expression.globalMatch(listing); it.hasNext();) {
        const auto m = it.next();
        v << QVariantMap{{u"id"_s, m.captured(1)}, {u"printer"_s, m.captured(2)}, {u"number"_s, m.captured(3)}, {u"who"_s, m.captured(4)}, {u"extent"_s, m.captured(5).toLongLong()}};
    }
    return v;
}
