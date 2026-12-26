// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDateTime>
#include <QObject>
#include <QVariantMap>

// App updates from the Store: only the state of the Store service and commands for it
class Updates : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loaded MEMBER m_loaded NOTIFY changed)
    Q_PROPERTY(bool automatically READ automatically NOTIFY changed)
    Q_PROPERTY(bool isChecking READ isChecking NOTIFY changed)
    Q_PROPERTY(bool is_running MEMBER m_isRunning NOTIFY changed)
    Q_PROPERTY(double ratio MEMBER m_ratio NOTIFY changed)
    Q_PROPERTY(int waiting MEMBER m_waiting NOTIFY changed)
    Q_PROPERTY(int awaitingApproval MEMBER m_awaitingApproval NOTIFY changed)
    Q_PROPERTY(QDateTime checkedAt MEMBER m_checkedAt NOTIFY changed)
    // Newest first: id, label, when, fromVersion, toVersion, isAutomatic, wasRolledBack, canRestore, isGoingBack
    Q_PROPERTY(QVariantList history MEMBER m_history NOTIFY changed)
    // A word from Work::Outcome
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit Updates(QObject *parent = nullptr);
    bool automatically() const { return m_status[QStringLiteral("automatically")].toBool(); }
    bool isChecking() const { return m_status[QStringLiteral("isChecking")].toBool(); }
    Q_INVOKABLE void setAutomatic(bool yes);
    Q_INVOKABLE void checkNow();
    Q_INVOKABLE void runUpdate();
    Q_INVOKABLE void undo(const QString &id);
    Q_INVOKABLE void closeError();
    Q_INVOKABLE void openStore();
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void load();
private:
    void invoke(const QString &method_name, const QVariantList &values = {});
    void receive(const QString &json);
    QVariantMap m_status;
    QVariantList m_history;
    QDateTime m_checkedAt;
    QString m_error, m_failedJob;
    double m_ratio = 0;
    int m_waiting = 0, m_awaitingApproval = 0;
    bool m_loaded = false, m_isRunning = false, m_isAsking = false, m_again = false;
};
