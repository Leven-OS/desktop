// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "reminders.h"
#include "bus.h"
#include <KIO/CommandLauncherJob>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QSaveFile>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

static const Bus::Goal Notification{u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s, u"org.freedesktop.Notifications"_s};
static QDateTime time(const QJsonValue &v) { return QDateTime::fromString(v.toString(), Qt::ISODate); }

Reminders::Decision Reminders::decide(const QList<Vec> &things, QHash<QString, Status> &statuses, const QDateTime &ted, bool doNotDisturb)
{
    constexpr int Late = 2 * 60;
    Decision r;
    for (const auto &v : things) {
        auto s = statuses.value(v.key);
        const auto when = s.stashed.isValid() ? s.stashed : v.when;
        if (s.dismissed.isValid() || !when.isValid() || when > ted)
            continue;
        auto end = v.allDay ? v.od.toLocalTime().date().addDays(1).startOfDay() : v.od.addSecs(Late);
        // One snoozed just before the start fires after it and is not missed
        if (s.stashed.isValid())
            end = qMax(end, s.stashed.addSecs(Late));
        const bool late = ted > end;
        // Events recorded after the fact (import, restore) or long forgotten are not reported
        if ((late && !s.stashed.isValid() && v.changed > v.when) || when.daysTo(ted) >= Memory) {
            s.dismissed = ted;
            statuses.insert(v.key, s);
            continue;
        }
        // Do Not Disturb delays a reminder, but not past the event start
        if (doNotDisturb && (v.allDay || late || v.od > ted))
            continue;
        (late ? r.missed : r.ted) << v;
    }
    return r;
}

QString Reminders::description(const Vec &v, const QDateTime &ted)
{
    const auto od = v.od.toLocalTime();
    const auto daysLeft = ted.toLocalTime().date().daysTo(od.date());
    const QString h = QLocale().toString(od.time(), QLocale::ShortFormat);
    const QString dayDate = QLocale().toString(od.date(), QLocale().language() == QLocale::Czech ? u"d. MMMM"_s : u"d MMMM"_s);
    const QString t = v.allDay ? (daysLeft == 0 ? tr("Today") : daysLeft == 1 ? tr("Tomorrow") : daysLeft == -1 ? tr("Yesterday") : dayDate)
                                : (daysLeft == 0 ? tr("Today at %1") : daysLeft == 1 ? tr("Tomorrow at %1") : daysLeft == -1 ? tr("Yesterday at %1") : tr("%2 at %1").replace(u"%2"_s, dayDate)).arg(h);
    return v.spot.isEmpty() ? t : t + u", "_s + v.spot;
}

Reminders::Reminders(const QString &folder, const QString &statuses, QObject *parent) : QObject(parent), m_folder(folder), m_file(statuses)
{
    QFile f(m_file);
    if (f.open(QIODevice::ReadOnly)) {
        const auto o = QJsonDocument::fromJson(f.readAll()).object();
        for (auto i = o.begin(); i != o.end(); ++i)
            m_statuses.insert(i.key(), {time(i.value()["dismissed"_L1]), time(i.value()["stashed"_L1])});
    }
    m_tick.setSingleShot(true);
    connect(&m_tick, &QTimer::timeout, this, &Reminders::proved);
    m_readAfter.setSingleShot(true);
    m_readAfter.setInterval(500);
    connect(&m_readAfter, &QTimer::timeout, this, &Reminders::load);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_readAfter, qOverload<>(&QTimer::start));
    // The folder does not report in-file changes and the overview has an end
    connect(&m_periodic, &QTimer::timeout, this, &Reminders::load);
    m_periodic.start(std::chrono::hours(3));
    connect(&m_overview, &QProcess::finished, this, [this](int code, QProcess::ExitStatus how) {
        if (how == QProcess::NormalExit && code == 0)
            receive(m_overview.readAllStandardOutput());
        else
            qWarning("Could not prepare the calendar overview");
        if (std::exchange(m_again, false))
            m_readAfter.start();
    });
    QDir().mkpath(m_folder + u"/links"_s);
    m_watcher.addPaths({m_folder, m_folder + u"/links"_s});
    connect(&m_toDownload, &QTimer::timeout, this, &Reminders::download);
    m_toDownload.start(std::chrono::minutes(15));
    QTimer::singleShot(40'000, this, &Reminders::download);
    auto s = QDBusConnection::sessionBus();
    s.connect(Notification.service, Notification.path, Notification.iface, u"ActionInvoked"_s, this, SLOT(action(uint,QString)));
    s.connect(Notification.service, Notification.path, Notification.iface, u"NotificationClosed"_s, this, SLOT(closed(uint,uint)));
    QTimer::singleShot(3000, this, &Reminders::load);
}

Reminders::~Reminders()
{
    for (auto *p : {&m_overview, &m_downloading}) {
        p->disconnect();
        p->kill();
        p->waitForFinished(500);
    }
}

static QString program(const QString &name)
{
    const QString beside = QCoreApplication::applicationDirPath() + u'/' + name;
    return QFileInfo::exists(beside) ? beside : name;
}

void Reminders::download()
{
    if (m_downloading.state() == QProcess::NotRunning && !QDir(m_folder + u"/links"_s).entryList({u"*.json"_s}, QDir::Files).isEmpty())
        m_downloading.start(program(u"leven-calendar-download"_s), {m_folder});
}

void Reminders::load()
{
    if (m_overview.state() != QProcess::NotRunning) {
        m_again = true;
        return;
    }
    if (QDir(m_folder).entryList({u"*.ics"_s}, QDir::Files).isEmpty() && QDir(m_folder + u"/links"_s).entryList({u"*.json"_s}, QDir::Files).isEmpty())
        return receive("{}");
    m_overview.start(program(u"leven-calendar-overview"_s), {m_folder});
    QTimer::singleShot(30'000, &m_overview, [this, pid = m_overview.processId()] { if (m_overview.processId() == pid) m_overview.kill(); });
}

void Reminders::receive(const QByteArray &json)
{
    const auto o = QJsonDocument::fromJson(json).object();
    QHash<QString, QVariantList> newer;
    for (const auto &x : o["occurrences"_L1].toArray()) {
        const auto od = time(x["od"_L1]).toLocalTime(), to_ = time(x["do"_L1]).toLocalTime();
        const bool allDay = x["allDay"_L1].toBool();
        const QVariantMap m{{u"label"_s, x["label"_L1].toString()}, {u"spot"_s, x["spot"_L1].toString()}, {u"allDay"_s, allDay}, {u"od"_s, od}, {u"do"_s, to_}};
        const QDate end = !allDay && to_ > od ? to_.addMSecs(-1).date() : to_.date();
        // Caps multi-year events
        for (QDate d = od.date(); d <= end && od.date().daysTo(d) < 400; d = d.addDays(1))
            newer[d.toString(Qt::ISODate)] << m;
    }
    QVariantMap days;
    for (auto i = newer.cbegin(); i != newer.cend(); ++i)
        days.insert(i.key(), i.value());
    m_things.clear();
    for (const auto &x : o["reminder"_L1].toArray())
        m_things << Vec{x["key"_L1].toString(), x["label"_L1].toString(), x["spot"_L1].toString(), x["allDay"_L1].toBool(), time(x["when"_L1]), time(x["changed"_L1]), time(x["od"_L1]), time(x["do"_L1])};
    if (days != m_days) {
        m_days = days;
        Q_EMIT daysEdited();
    }
    proved();
}

void Reminders::setDoNotDisturb(bool yes)
{
    if (std::exchange(m_doNotDisturb, yes) != yes)
        proved();
}

void Reminders::proved()
{
    const auto ted = QDateTime::currentDateTimeUtc();
    const auto pred = m_statuses.size();
    QList<Vec> things;
    for (const auto &v : std::as_const(m_things))
        if (!m_onScreen.contains(v.key))
            things << v;
    const auto r = decide(things, m_statuses, ted, m_doNotDisturb);
    for (const auto &v : r.ted)
        reveal({v}, false, ted);
    if (!r.missed.isEmpty())
        reveal(r.missed, true, ted);
    if (m_statuses.size() != pred)
        save();
    // Next moment something can happen, at most ten minutes because of suspend
    qint64 za = -1;
    for (const auto &v : std::as_const(things)) {
        const auto s = m_statuses.value(v.key);
        if (s.dismissed.isValid())
            continue;
        const auto when = s.stashed.isValid() ? s.stashed : v.when;
        const auto further = when > ted ? when : v.od;
        if (further > ted && (za < 0 || ted.msecsTo(further) < za))
            za = ted.msecsTo(further);
    }
    if (za < 0)
        m_tick.stop();
    else
        m_tick.start(int(qBound(qint64(200), za + 50, qint64(600'000))));
}

void Reminders::reveal(const QList<Vec> &things, bool missed, const QDateTime &ted)
{
    Revealed u;
    QStringList lines;
    for (const auto &v : things) {
        u.keyHandler << v.key;
        lines << (things.size() > 1 ? v.label + u": "_s : QString()) + description(v, ted);
    }
    u.den = things.first().od.toLocalTime().date();
    m_onScreen << u.keyHandler;
    if (lines.size() > 5)
        lines = lines.mid(0, 4) << tr("and %n more", nullptr, int(lines.size()) - 4);
    const QString headline = !missed ? things.first().label : things.size() == 1 ? tr("Missed: %1").arg(things.first().label) : tr("%n missed reminder(s)", nullptr, int(things.size()));
    // default = click on the notification; bypasses Do Not Disturb only if urgent
    QStringList action{u"default"_s, tr("Open"), u"openButton"_s, tr("Open")};
    if (!missed)
        action << u"postpone"_s << tr("In 10 minutes");
    Bus::call(this, Notification, u"Notify"_s, {tr("Calendar"), 0u, u"office-calendar"_s, headline, lines.join(u'\n').toHtmlEscaped(), action,
        QVariantMap{{u"desktop-entry"_s, QStringLiteral(PROJECT_ID ".calendar")}, {u"urgency"_s, QVariant::fromValue(uchar(m_doNotDisturb ? 2 : 1))}}, 0}, [this, u](const QDBusMessage &o) {
        if (!Bus::failed(o)) {
            m_revealed.insert(o.arguments().value(0).toUInt(), u);
            return;
        }
        for (const auto &k : u.keyHandler)
            m_onScreen.removeAll(k);
        m_tick.start(10'000);
    }, QDBusConnection::sessionBus());
}

void Reminders::handle(uint notification, bool postpone)
{
    const auto u = m_revealed.take(notification);
    const auto ted = QDateTime::currentDateTimeUtc();
    for (const auto &k : u.keyHandler) {
        m_onScreen.removeAll(k);
        m_statuses.insert(k, postpone ? Status{{}, ted.addSecs(Delay)} : Status{ted, {}});
    }
    if (!u.keyHandler.isEmpty()) {
        save();
        proved();
    }
}
void Reminders::action(uint notification, const QString &whichOne)
{
    if (!m_revealed.contains(notification))
        return;
    const auto den = m_revealed[notification].den;
    handle(notification, whichOne == u"postpone"_s);
    if (whichOne != u"postpone"_s)
        open_up(den);
    Bus::call(this, Notification, u"CloseNotification"_s, {notification}, {}, QDBusConnection::sessionBus());
}
// The pressed button arrives after the close and must take precedence
void Reminders::closed(uint notification, uint) { QTimer::singleShot(1500, this, [=, this] { handle(notification, false); }); }

void Reminders::save() const
{
    QJsonObject o;
    const auto ted = QDateTime::currentDateTimeUtc();
    for (auto i = m_statuses.begin(); i != m_statuses.end(); ++i)
        if (!i->dismissed.isValid() || i->dismissed.daysTo(ted) < 60)
            o.insert(i.key(), QJsonObject{{"dismissed"_L1, i->dismissed.toString(Qt::ISODate)}, {"stashed"_L1, i->stashed.toString(Qt::ISODate)}});
    QDir().mkpath(QFileInfo(m_file).absolutePath());
    QSaveFile f(m_file);
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(o).toJson()) < 0 || !f.commit())
        qWarning("Cannot save reminder state to %s", qUtf8Printable(m_file));
}

void Reminders::open_up(const QDate &den) const
{
    auto *job = new KIO::CommandLauncherJob(u"leven-calendar"_s, {u"--den"_s, den.toString(Qt::ISODate)});
    job->setDesktopName(QStringLiteral(PROJECT_ID ".calendar"));
    job->start();
}
