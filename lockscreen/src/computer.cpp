// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "computer.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

using namespace Qt::StringLiterals;

static QDBusMessage message(const QString &method_name) { return QDBusMessage::createMethodCall(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s, method_name); }

Computer::Computer(QObject *parent) : QObject(parent), m_trial(qEnvironmentVariableIsSet("LEVEN_TRIAL"))
{
    if (m_trial) {
        m_turnOff = m_restart = true;
        return;
    }
    ask(u"CanPowerOff"_s, &m_turnOff);
    ask(u"CanReboot"_s, &m_restart);
}

void Computer::ask(const QString &method_name, bool *destination)
{
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(message(method_name)), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, destination] {
        w->deleteLater();
        // „challenge“ would need an admin password window hidden behind the lock
        const QDBusPendingReply<QString> o = *w;
        *destination = !o.isError() && o.value() == u"yes"_s;
        Q_EMIT changed();
    });
}

void Computer::proved(const QString &method_name)
{
    if (m_trial) {
        qInfo("TRIAL %s", qUtf8Printable(method_name));
        return;
    }
    auto m = message(method_name);
    m << false;
    QDBusConnection::systemBus().asyncCall(m);
}

void Computer::turnOff() { proved(u"PowerOff"_s); }
void Computer::reboot() { proved(u"Reboot"_s); }
