// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QObject>

// What is ringing per the shell, alarms can be stopped without a password
class Alarm : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList ringing READ ringing NOTIFY changed)
public:
    explicit Alarm(QObject *parent = nullptr) : QObject(parent)
    {
        QDBusConnection::sessionBus().connect(QStringLiteral(PROJECT_ID ".Shell"), QStringLiteral("/Alarms"), QStringLiteral(PROJECT_ID ".Alarms"), QStringLiteral("ringingEdited"), this, SLOT(ask()));
        ask();
    }
    QStringList ringing() const { return m_ringing; }
    Q_INVOKABLE void turnOff() { call(QStringLiteral("turnOff")); }
    Q_INVOKABLE void stash() { call(QStringLiteral("stash")); }
public Q_SLOTS:
    void ask()
    {
        auto *w = new QDBusPendingCallWatcher(call(QStringLiteral("whatRings")), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
            w->deleteLater();
            const QDBusPendingReply<QStringList> o = *w;
            const QStringList newer = o.isError() ? QStringList() : o.value();
            if (newer == m_ringing)
                return;
            m_ringing = newer;
            Q_EMIT changed();
        });
    }
Q_SIGNALS:
    void changed();
private:
    static QDBusPendingCall call(const QString &method_name)
    {
        return QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(QStringLiteral(PROJECT_ID ".Shell"), QStringLiteral("/Alarms"), QStringLiteral(PROJECT_ID ".Alarms"), method_name));
    }
    QStringList m_ringing;
};
