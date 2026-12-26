// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ringing.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QStandardPaths>

using namespace Qt::StringLiterals;
using Alarms::Alarm;

namespace {
bool isTimer(const QString &id) { return id.startsWith(u"countdown-"_s); }
// A clock set back over an hour voids future records; smaller shifts must not ring twice
bool fromFuture(const QDateTime &t, const QDateTime &ted) { return t.isValid() && ted.secsTo(t) > 3600; }
}

Ringing::Ringing(const QString &assignment, const QString &statuses, bool live, QObject *parent)
    : QObject(parent), m_assignment(assignment), m_statuses(statuses), m_live(live), m_s(Alarms::loadStatuses(statuses))
{
    m_tick.setSingleShot(true);
    m_tick.setTimerType(Qt::PreciseTimer);
    if (!live)
        return;
    connect(&m_tick, &QTimer::timeout, this, [this] { proved(); });
    connect(this, &Ringing::missedSignal, this, &Ringing::reportMissed);
    // The file is replaced on save, so watch the whole folder
    const QString folder = QFileInfo(assignment).absolutePath();
    QDir().mkpath(folder);
    m_watcher.addPath(folder);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { proved(); });
    // Plays once, then again after a short pause while something rings
    connect(&m_sound, &QProcess::finished, this, [this](int code) { QTimer::singleShot(code ? 5000 : 700, this, [this] { alignSound(); }); });
    proved();
}

Ringing::~Ringing()
{
    m_sound.disconnect();
    m_sound.kill();
    m_sound.waitForFinished(500);
}

QStringList Ringing::ringing() const
{
    QStringList v;
    for (auto i = m_s.begin(); i != m_s.end(); ++i)
        if (i->ringing.isValid())
            v << (isTimer(i.key()) ? QString() : QLocale().toString(i->dueTime.toLocalTime().time(), QLocale::ShortFormat));
    return v;
}

QDateTime Ringing::timerEnd() const
{
    const auto s = m_s.value(m_z.countdown.id());
    if (!m_z.countdown.is_running() || s.dismissed.isValid() || s.ringing.isValid())
        return {};
    return s.stashed.isValid() ? s.stashed : m_z.countdown.end;
}

// Only the Hodiny app writes the input; here the timer is marked as handled
void Ringing::cancelTimer()
{
    if (!timerEnd().isValid())
        return;
    auto &s = m_s[m_z.countdown.id()];
    s.dismissed = m_z.countdown.end;
    s.stashed = {};
    Alarms::saveStatuses(m_statuses, m_s);
    Q_EMIT changed();
    if (m_live)
        proved();
}

void Ringing::proved(const QDateTime &ted)
{
    m_z = Alarms::loadRequest(m_assignment);
    const Alarms::Statuses prior = m_s;
    const QStringList wasRinging = ringing();
    QList<std::pair<QDateTime, bool>> lapsed;
    const auto lapse = [&](Alarms::Status &s, const QDateTime &dueTime, bool countdown) {
        s.dismissed = dueTime;
        s.stashed = s.ringing = s.dueTime = {};
        lapsed << std::pair{dueTime, countdown};
    };

    QStringList validLength;
    const auto handle = [&](const QString &id, bool turnedOn, const auto &dueTime) {
        validLength << id;
        Alarms::Status &s = m_s[id];
        if (!turnedOn) {
            if (s.ringing.isValid())
                s.dismissed = s.dueTime;
            s.stashed = s.ringing = s.dueTime = {};
            return;
        }
        if (s.ringing.isValid()) {
            if (const qint64 how = s.ringing.secsTo(ted); how >= MaxRinging || how < -3600)
                lapse(s, s.dueTime, isTimer(id));
            return;
        }
        const QDateTime t = s.stashed.isValid() ? s.stashed : dueTime(s);
        if (!t.isValid() || t > ted)
            return;
        if (t.secsTo(ted) <= MaxDelay) {
            s.ringing = ted;
            s.dueTime = t;
            s.stashed = {};
        } else {
            lapse(s, t, isTimer(id));
        }
    };
    for (const Alarm &b : std::as_const(m_z.alarms))
        handle(b.id, b.turnedOn, [&](const Alarms::Status &s) -> QDateTime {
            if (b.recurrence == Alarm::Once)
                return Alarms::upcoming(b, s, ted);
            QDateTime od = fromFuture(b.assignedAt, ted) || !b.assignedAt.isValid() ? ted : b.assignedAt;
            if (s.dismissed.isValid() && !fromFuture(s.dismissed, ted))
                od = qMax(od, s.dismissed);
            // After a long power-off report only the last missed one
            QDateTime t = Alarms::following(b, qMax(od, ted.addDays(-8)));
            for (QDateTime n = Alarms::following(b, t); n.isValid() && n <= ted; n = Alarms::following(b, t))
                t = n;
            return t;
        });
    if (m_z.countdown.is_running())
        handle(m_z.countdown.id(), true, [&](const Alarms::Status &s) { return s.dismissed.isValid() ? QDateTime() : m_z.countdown.end; });
    m_s.removeIf([&](const Alarms::Statuses::iterator &i) { return !validLength.contains(i.key()); });

    const auto allSame = [](const Alarms::Status &a, const Alarms::Status &b) { return a.dismissed == b.dismissed && a.stashed == b.stashed && a.ringing == b.ringing && a.dueTime == b.dueTime; };
    bool change = prior.size() != m_s.size();
    for (auto i = m_s.cbegin(); !change && i != m_s.cend(); ++i)
        change = !prior.contains(i.key()) || !allSame(*i, prior[i.key()]);
    if (change) {
        if (!Alarms::saveStatuses(m_statuses, m_s))
            qWarning("Cannot save alarm state to %s", qUtf8Printable(m_statuses));
        Q_EMIT changed();
    }
    if (wasRinging != ringing())
        Q_EMIT ringingEdited();
    for (const auto &[dueTime, countdown] : std::as_const(lapsed))
        Q_EMIT missedSignal(dueTime, countdown);
    if (m_live) {
        alignSound();
        alignSuspend(ted);
        schedule(ted);
    }
}

void Ringing::terminate(const QDateTime &ted, bool postpone)
{
    bool something = false;
    for (auto &s : m_s) {
        if (!s.ringing.isValid())
            continue;
        something = true;
        s.dismissed = s.dueTime;
        s.stashed = postpone ? ted.addSecs(Delay) : QDateTime();
        s.ringing = s.dueTime = {};
    }
    if (!something)
        return;
    Alarms::saveStatuses(m_statuses, m_s);
    Q_EMIT changed();
    Q_EMIT ringingEdited();
    if (m_live)
        proved(ted);
}

QDateTime Ringing::upcoming(const QDateTime &ted) const
{
    QDateTime v;
    const auto add = [&](const QDateTime &t) { if (t.isValid() && (!v.isValid() || t < v)) v = t; };
    for (const Alarm &b : m_z.alarms)
        add(Alarms::upcoming(b, m_s.value(b.id), ted));
    if (m_z.countdown.is_running())
        if (const auto s = m_s.value(m_z.countdown.id()); s.stashed.isValid() || !s.dismissed.isValid())
            add(s.stashed.isValid() ? s.stashed : m_z.countdown.end);
    return v;
}

void Ringing::schedule(const QDateTime &ted)
{
    const QDateTime t = upcoming(ted);
    if (!t.isValid() && !somethingRings()) {
        m_tick.stop();
        return;
    }
    // Read real time at least once a minute, a long timer lags after suspend
    m_tick.start(t.isValid() ? int(qBound(qint64(50), ted.msecsTo(t), qint64(60'000))) : 60'000);
}

void Ringing::alignSound()
{
    if (!somethingRings()) {
        if (m_sound.state() != QProcess::NotRunning)
            m_sound.terminate();
        return;
    }
    if (m_sound.state() != QProcess::NotRunning)
        return;
    for (const auto &pack : {u"ocean"_s, u"freedesktop"_s})
        if (const QString f = QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"sounds/"_s + pack + u"/stereo/alarm-clock-elapsed.oga"_s); !f.isEmpty()) {
            m_sound.start(u"pw-play"_s, {f});
            return;
        }
}

// A timer always keeps the computer awake, an alarm only within 12 hours on AC
void Ringing::alignSuspend(const QDateTime &ted)
{
    if (somethingRings() || (m_z.countdown.is_running() && !m_s.value(m_z.countdown.id()).dismissed.isValid())) {
        setWakefulness(true);
        return;
    }
    const QDateTime t = upcoming(ted);
    if (!t.isValid() || ted.secsTo(t) > 12 * 3600) {
        setWakefulness(false);
        return;
    }
    auto z = QDBusMessage::createMethodCall(u"org.freedesktop.UPower"_s, u"/org/freedesktop/UPower"_s, u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
    z.setArguments({u"org.freedesktop.UPower"_s, u"OnBattery"_s});
    auto *waiting = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(z), this);
    connect(waiting, &QDBusPendingCallWatcher::finished, this, [this, waiting] {
        waiting->deleteLater();
        const QDBusPendingReply<QDBusVariant> o = *waiting;
        // Without UPower it is a desktop computer
        setWakefulness(o.isError() || !o.value().variant().toBool());
    });
}

void Ringing::setWakefulness(bool yes)
{
    if (yes == m_stayingAwake)
        return;
    m_stayingAwake = yes;
    const auto calling = [](const QString &method_name, const QVariantList &params) {
        auto z = QDBusMessage::createMethodCall(u"org.freedesktop.PowerManagement"_s, u"/org/freedesktop/PowerManagement/Inhibit"_s, u"org.freedesktop.PowerManagement.Inhibit"_s, method_name);
        z.setArguments(params);
        return QDBusConnection::sessionBus().asyncCall(z);
    };
    const int request = ++m_request;
    if (!yes) {
        if (m_awakeCookie)
            calling(u"UnInhibit"_s, {m_awakeCookie});
        m_awakeCookie = 0;
        return;
    }
    auto *waiting = new QDBusPendingCallWatcher(calling(u"Inhibit"_s, {tr("Clock"), tr("An alarm or timer is set")}), this);
    connect(waiting, &QDBusPendingCallWatcher::finished, this, [this, waiting, calling, request] {
        waiting->deleteLater();
        const QDBusPendingReply<uint> o = *waiting;
        if (o.isError()) {
            if (request == m_request)
                m_stayingAwake = false;
        } else if (request == m_request) {
            m_awakeCookie = o.value();
        } else {
            calling(u"UnInhibit"_s, {o.value()});
        }
    });
}

void Ringing::reportMissed(const QDateTime &dueTime, bool countdown)
{
    const QString time = QLocale().toString(dueTime.toLocalTime().time(), QLocale::ShortFormat);
    auto z = QDBusMessage::createMethodCall(u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s, u"org.freedesktop.Notifications"_s, u"Notify"_s);
    z.setArguments({tr("Clock"), 0u, u"clock"_s, countdown ? tr("Missed timer") : tr("Missed alarm"), countdown ? tr("It ended at %1.").arg(time) : tr("It was set for %1.").arg(time), QStringList(), QVariantMap{{u"urgency"_s, QVariant::fromValue(uchar(1))}}, 0});
    QDBusConnection::sessionBus().asyncCall(z);
}
