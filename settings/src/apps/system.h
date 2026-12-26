// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDateTime>
#include <QFileSystemWatcher>
#include <QObject>

// System updates (updates/leven-updates): state is in files, only an admin changes it
class SystemUpdate : public QObject
{
    Q_OBJECT
    // The test USB stick and foreign systems have no versions, nothing is shown
    Q_PROPERTY(bool supported MEMBER m_supported CONSTANT)
    // nothing, downloaded, ready, error
    Q_PROPERTY(QString status MEMBER m_status NOTIFY changed)
    // spot, internet, packages, interrupted, installation…
    Q_PROPERTY(QString reason MEMBER m_reason NOTIFY changed)
    Q_PROPERTY(int count MEMBER m_count NOTIFY changed)
    Q_PROPERTY(QDateTime checkedAt MEMBER m_checkedAt NOTIFY changed)
    Q_PROPERTY(bool automatically MEMBER m_automatically NOTIFY changed)
    // The last new version failed to boot and was rolled back, until dismissed
    Q_PROPERTY(bool wasRolledBack MEMBER m_wasRolledBack NOTIFY changed)
    Q_PROPERTY(bool notTransferred MEMBER m_notTransferred NOTIFY changed)
    Q_PROPERTY(bool isChecking MEMBER m_isChecking NOTIFY changed)
    Q_PROPERTY(bool working MEMBER m_working NOTIFY changed)
    Q_PROPERTY(bool hasFailed MEMBER m_hasFailed NOTIFY changed)
public:
    explicit SystemUpdate(QObject *parent = nullptr);
    Q_INVOKABLE void checkNow();
    Q_INVOKABLE void approve(bool yes);
    Q_INVOKABLE void setAutomatic(bool yes);
    Q_INVOKABLE void reboot();
    Q_INVOKABLE void closeUp();
Q_SIGNALS:
    void changed();
private:
    void load();
    void launch(const QString &program, const QStringList &co, bool *onSuccess);
    QString file(const QString &name) const;
    QString m_root, m_status, m_reason;
    QFileSystemWatcher m_watcher;
    QDateTime m_checkedAt;
    int m_count = 0;
    bool m_supported = false, m_automatically = false, m_wasRolledBack = false, m_notTransferred = false, m_isChecking = false, m_working = false, m_hasFailed = false;
};
