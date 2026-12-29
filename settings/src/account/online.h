// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDBusMessage>
#include <QJsonValue>
#include <QObject>
#include <QVariantList>
#include <functional>

// Online accounts held by the account service
class Online : public QObject
{
    Q_OBJECT
    // False while the service cannot be reached
    Q_PROPERTY(bool available MEMBER m_available NOTIFY changed)
    // id, provider, address, user, name, problem, drives (name, on, path)
    Q_PROPERTY(QVariantList accounts MEMBER m_accounts NOTIFY changed)
    // address, name
    Q_PROPERTY(QVariantList found MEMBER m_found NOTIFY changed)
    Q_PROPERTY(bool searching MEMBER m_searching NOTIFY changed)
    Q_PROPERTY(bool working MEMBER m_working NOTIFY changed)
    // Error code of the last request, empty = fine
    Q_PROPERTY(QString problem MEMBER m_problem NOTIFY changed)
public:
    explicit Online(QObject *parent = nullptr);
    Q_INVOKABLE void search();
    Q_INVOKABLE void add(const QString &address, const QString &user, const QString &password);
    Q_INVOKABLE void reconnect(const QString &id);
    Q_INVOKABLE void setDrive(const QString &id, const QString &drive, bool on);
    Q_INVOKABLE void remove(const QString &id);
    Q_INVOKABLE void closeError() { m_problem.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
    void added();
private Q_SLOTS:
    void load();
private:
    using Done = std::function<void(const QJsonValue &, const QString &error)>;
    void call(const QString &method_name, const QVariantList &values, const Done &done);
    void change(const QString &method_name, const QVariantList &values, const std::function<void()> &then = {});
    QVariantList m_accounts, m_found;
    QString m_problem;
    bool m_available = false, m_searching = false, m_working = false;
};
