// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "alarms.h"
#include <QFileSystemWatcher>
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QStringList>

// Rings alarms and the timer even with the Hodiny app closed
class Ringing : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", PROJECT_ID ".Alarms")
    // What is ringing: alarm times, empty string for the timer; empty list = silence
    Q_PROPERTY(QStringList ringing READ ringing NOTIFY changed)
    // When the running timer rings, invalid = not running
    Q_PROPERTY(QDateTime timerEnd READ timerEnd NOTIFY changed)
public:
    static constexpr int MaxDelay = 2 * 60, MaxRinging = Alarms::Countdown::MaxRinging, Delay = 10 * 60;
    // Without sound and system services in tests
    Ringing(const QString &assignment, const QString &statuses, bool live, QObject *parent = nullptr);
    ~Ringing() override;
    QStringList ringing() const;
    QDateTime timerEnd() const;
    Q_INVOKABLE void cancelTimer();
    void proved(const QDateTime &ted = QDateTime::currentDateTimeUtc());
    // Next event time, invalid = nothing to watch
    QDateTime upcoming(const QDateTime &ted) const;
public Q_SLOTS:
    Q_SCRIPTABLE void turnOff() { terminate(QDateTime::currentDateTimeUtc(), false); }
    Q_SCRIPTABLE void stash() { terminate(QDateTime::currentDateTimeUtc(), true); }
    Q_SCRIPTABLE QStringList whatRings() const { return ringing(); }
    Q_SCRIPTABLE bool somethingRings() const { return !ringing().isEmpty(); }
public:
    void terminate(const QDateTime &ted, bool postpone);
Q_SIGNALS:
    void changed();
    Q_SCRIPTABLE void ringingEdited();
    void missedSignal(const QDateTime &dueTime, bool countdown);
private:
    void schedule(const QDateTime &ted);
    void alignSound();
    void alignSuspend(const QDateTime &ted);
    void setWakefulness(bool yes);
    void reportMissed(const QDateTime &dueTime, bool countdown);
    const QString m_assignment, m_statuses;
    const bool m_live;
    Alarms::Assignment m_z;
    Alarms::Statuses m_s;
    QTimer m_tick;
    QFileSystemWatcher m_watcher;
    QProcess m_sound;
    uint m_awakeCookie = 0;
    bool m_stayingAwake = false;
    int m_request = 0;
};
