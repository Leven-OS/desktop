// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "bus.h"
#include <QObject>
#include <QStringList>
#include <QTimer>

// PIN sign-in: the Linux Hello service keeps the PIN, our root helper says where it is asked
class Hello : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool installed MEMBER m_installed CONSTANT)
    Q_PROPERTY(bool loaded MEMBER m_loaded NOTIFY changed)
    Q_PROPERTY(bool chip MEMBER m_chip NOTIFY changed)
    // The signed-in account has a PIN and may be asked for it
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool hasPin MEMBER m_hasPin NOTIFY changed)
    Q_PROPERTY(bool greeter MEMBER m_greeter NOTIFY changed)
    Q_PROPERTY(bool signIn MEMBER m_signIn NOTIFY changed)
    Q_PROPERTY(bool unlock MEMBER m_unlock NOTIFY changed)
    Q_PROPERTY(bool admin MEMBER m_admin NOTIFY changed)
    Q_PROPERTY(bool working MEMBER m_working NOTIFY changed)
    Q_PROPERTY(int shortest MEMBER m_shortest NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit Hello(QObject *parent = nullptr);
    bool ready() const { return m_enrolled && m_hasPin; }

    Q_INVOKABLE void load();
    // An empty current PIN sets the first one
    Q_INVOKABLE void save(const QString &current, const QString &pin);
    Q_INVOKABLE void removePin();
    // use = signin, unlock or admin
    Q_INVOKABLE void setUse(const QString &use, bool on);
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void heard(const QString &prompt, const QString &result, const QString &reason, uint seconds);
private:
    void helper(const QStringList &words, const std::function<void()> &then);
    void readAgent();
    void job(const QString &member, const QList<QByteArray> &secrets, const std::function<void()> &then);
    void agent(const QString &member, const QVariantList &values, const std::function<void()> &then);
    bool sendPin(const QByteArray &pin) const;
    void finish(const QString &error = {});
    void closePrompt();

    QString m_root, m_prompt, m_error;
    std::function<void()> m_done;
    QTimer m_patience;
    int m_shortest = 6;
    bool m_installed = false, m_loaded = false, m_chip = false, m_running = false, m_enrolled = false, m_hasPin = false;
    bool m_greeter = false, m_signIn = false, m_unlock = false, m_admin = false, m_working = false;
};
