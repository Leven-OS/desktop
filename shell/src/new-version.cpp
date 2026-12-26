// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "new-version.h"
#include "bus.h"
#include <KIO/CommandLauncherJob>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QTimer>

using namespace Qt::StringLiterals;

static const Bus::Goal Notification{u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s, u"org.freedesktop.Notifications"_s};
static constexpr int QuietDays = 7;

NewVersion::NewVersion(QObject *parent) : QObject(parent), m_folder(qEnvironmentVariable("LEVEN_UPDATES_ROOT") + u"/var/lib/leven-updates"_s)
{
    if (!QFileInfo(m_folder).isDir() || !m_watcher.addPath(m_folder))
        return;
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &NewVersion::takeLook);
    QDBusConnection::sessionBus().connect(Notification.service, Notification.path, Notification.iface, u"ActionInvoked"_s, this, SLOT(action(uint,QString)));
    QTimer::singleShot(8000, this, &NewVersion::takeLook);
}

void NewVersion::takeLook()
{
    QSettings memory;
    memory.beginGroup("NewVersion"_L1);
    if (const QFileInfo n(m_folder + u"/failure"_s); n.exists()) {
        const qint64 when = n.lastModified().toSecsSinceEpoch();
        if (memory.value(u"failure"_s).toLongLong() != when) {
            memory.setValue(u"failure"_s, when);
            return notify(tr("The computer went back"), tr("The new version didn't work. Your files are safe."));
        }
    }
    QFile f(m_folder + u"/status"_s);
    if (!f.open(QIODevice::ReadOnly) || f.readAll().trimmed() != "downloaded")
        return;
    const auto ted = QDateTime::currentDateTime(), lastTime = memory.value(u"reminded"_s).toDateTime();
    if (lastTime.isValid() && lastTime <= ted && lastTime.daysTo(ted) < QuietDays)
        return;
    memory.setValue(u"reminded"_s, ted);
    notify(tr("A new version is ready"), tr("It can install at the next start."));
}

void NewVersion::notify(const QString &headline, const QString &text)
{
    Bus::call(this, Notification, u"Notify"_s, {tr("System"), m_notification, u"system-software-update"_s, headline, text, QStringList{u"default"_s, tr("Show"), u"reveal"_s, tr("Show")},
        QVariantMap{{u"desktop-entry"_s, QStringLiteral(PROJECT_ID ".settings")}}, -1}, [this](const QDBusMessage &o) {
        if (!Bus::failed(o))
            m_notification = o.arguments().value(0).toUInt();
    }, QDBusConnection::sessionBus());
}

void NewVersion::action(uint notification, const QString &)
{
    if (notification != m_notification || !notification)
        return;
    auto *job = new KIO::CommandLauncherJob(u"leven-settings"_s, {u"updates"_s});
    job->setDesktopName(QStringLiteral(PROJECT_ID ".settings"));
    job->start();
}
