// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "settings.h"
#include <QDateTime>
#include <QTimer>
#include <optional>

// Time-scheduled toggle acting only at start and end; keys prefix + Scheduled, From, To, Last
class ByClock : public QObject
{
    Q_OBJECT
public:
    struct Boundary { QDateTime when; bool beginning; };
    // Last start or end before the given time; minutes from midnight, end may be next day
    static std::optional<Boundary> latest(const QDateTime &ted, int od, int end)
    {
        std::optional<Boundary> v;
        if (od == end)
            return v;
        for (int den : {-1, 0})
            for (bool beginning : {true, false}) {
                const QDateTime when(ted.date().addDays(den), QTime(0, 0).addSecs((beginning ? od : end) * 60));
                if (when <= ted && (!v || when > v->when))
                    v = Boundary{when, beginning};
            }
        return v;
    }
    // hned: on enable also apply being outside the time range
    ByClock(Settings &n, const QString &prefix, const QString &goal, bool immediateLimit, QObject *parent = nullptr) : QObject(parent), m_n(n), m_prefix(prefix), m_goal(goal), m_immediateLimit(immediateLimit)
    {
        // A long timer would lag after suspend, a minute check does not
        m_tick.setTimerType(Qt::VeryCoarseTimer);
        m_tick.setInterval(60'000);
        connect(&m_tick, &QTimer::timeout, this, [this] { checkNow(); });
        connect(&n, &Settings::changed, this, [this] { checkNow(); });
        checkNow();
    }
    void checkNow(const QDateTime &ted = QDateTime::currentDateTime())
    {
        if (!value(u"Scheduled").toBool()) {
            m_tick.stop();
            return;
        }
        if (!m_tick.isActive())
            m_tick.start();
        const auto h = latest(ted, value(u"From").toInt() % 1440, value(u"To").toInt() % 1440);
        QDateTime lastTime = QDateTime::fromString(value(u"Last").toString(), Qt::ISODate);
        // Entry from the future means the clock went back; two hours tolerate DST and sync
        if (lastTime.isValid() && lastTime > ted.addSecs(7200))
            lastTime = {};
        if (!h || (lastTime.isValid() && h->when <= lastTime))
            return;
        m_n.apply(m_prefix + QStringLiteral("Last"), h->when.toString(Qt::ISODate));
        if (h->beginning || lastTime.isValid() || m_immediateLimit)
            m_n.apply(m_goal, h->beginning);
    }
private:
    QJsonValue value(QStringView end) const { return m_n.value(m_prefix + end); }
    Settings &m_n;
    const QString m_prefix, m_goal;
    const bool m_immediateLimit;
    QTimer m_tick;
};
