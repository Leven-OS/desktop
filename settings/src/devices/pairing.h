// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QObject>

// Answers BlueZ during pairing: shows a code, asks to confirm it, or asks for a PIN
class Pairing : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Agent1")
    // Empty = idle; confirmButton, shouldReveal (type it on the device), enter (PIN), allow
    Q_PROPERTY(QString question MEMBER m_question NOTIFY changed)
    Q_PROPERTY(QString devices MEMBER m_devices NOTIFY changed)
    Q_PROPERTY(QString code MEMBER m_code NOTIFY changed)
public:
    using QObject::QObject;
    static constexpr auto PathBar = "/Settings/Pairing";
    void write(bool signIn);
    void end();
    Q_INVOKABLE void yes(const QString &code = {});
    Q_INVOKABLE void ne();
public Q_SLOTS:
    Q_SCRIPTABLE void Release() { end(); }
    Q_SCRIPTABLE void Cancel();
    Q_SCRIPTABLE QString RequestPinCode(const QDBusObjectPath &devices);
    Q_SCRIPTABLE void DisplayPinCode(const QDBusObjectPath &devices, const QString &code);
    Q_SCRIPTABLE uint RequestPasskey(const QDBusObjectPath &devices);
    Q_SCRIPTABLE void DisplayPasskey(const QDBusObjectPath &devices, uint code, ushort typed);
    Q_SCRIPTABLE void RequestConfirmation(const QDBusObjectPath &devices, uint code);
    Q_SCRIPTABLE void RequestAuthorization(const QDBusObjectPath &devices);
    Q_SCRIPTABLE void AuthorizeService(const QDBusObjectPath &devices, const QString &service);
Q_SIGNALS:
    void changed();
    void cancelled();
private:
    void ask(const QString &question, const QDBusObjectPath &devices, const QString &code, bool waiting);
    QString m_question, m_devices, m_code;
    // Message BlueZ expects a reply to
    QDBusMessage m_waiting;
    bool m_number = false;
};
