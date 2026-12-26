// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>

// Shutdown and restart from the lock screen; with LEVEN_TRIAL only logs the action
class Computer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool trial READ trial CONSTANT)
    Q_PROPERTY(bool canPowerOff READ canPowerOff NOTIFY changed)
    Q_PROPERTY(bool canRestart READ canRestart NOTIFY changed)
public:
    explicit Computer(QObject *parent = nullptr);
    bool trial() const { return m_trial; }
    bool canPowerOff() const { return m_turnOff; }
    bool canRestart() const { return m_restart; }
    Q_INVOKABLE void turnOff();
    Q_INVOKABLE void reboot();
Q_SIGNALS:
    void changed();
private:
    void ask(const QString &method_name, bool *destination);
    void proved(const QString &method_name);
    bool m_trial, m_turnOff = false, m_restart = false;
};
