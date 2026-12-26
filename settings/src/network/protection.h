// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network.h"
#include <QTimer>
#include <QVariantList>

// Incoming network access; firewalld runtime and permanent rules are changed together
class Protection : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loaded MEMBER m_loaded NOTIFY changed)
    Q_PROPERTY(bool is_running MEMBER m_isRunning NOTIFY changed)
    Q_PROPERTY(bool working MEMBER m_working NOTIFY changed)
    // homeDevice, outside, or other (zone set by someone else)
    Q_PROPERTY(QString spot READ spot NOTIFY changed)
    Q_PROPERTY(QString zone MEMBER m_zone NOTIFY changed)
    // Network it applies to, empty = all
    Q_PROPERTY(QString network READ network NOTIFY changed)
    // id, label, description, allowed, persistent
    Q_PROPERTY(QVariantList services MEMBER m_services NOTIFY changed)
    // Allowed services we have no human name for
    Q_PROPERTY(QVariantList others MEMBER m_others NOTIFY changed)
    // port, protocol, is_running, persistent
    Q_PROPERTY(QVariantList ports MEMBER m_ports NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit Protection(QObject *parent = nullptr);
    QString spot() const { return m_zone == QStringLiteral("home") ? QStringLiteral("homeDevice") : m_zone == QStringLiteral("public") ? QStringLiteral("outside") : QStringLiteral("other"); }
    QString network() const;
    // "8080" or "6000-6010", returns an error explanation or empty
    Q_INVOKABLE static QString inspectPort(const QString &port);
    Q_INVOKABLE void setSpot(bool homeDevice);
    Q_INVOKABLE void setService(const QString &id, bool allow);
    Q_INVOKABLE void addPort(const QString &port, const QString &protocol, bool permanently);
    Q_INVOKABLE void removePort(const QString &port, const QString &protocol);
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void again() { m_reading.start(); }
private:
    // One rule: service {name} or port {number, protocol}
    struct Rule { QString kind; QStringList values; };
    void load();
    void readZone(int roundNumber);
    void done(int roundNumber);
    void build();
    void alter(QList<Rule> rules, bool allow, bool permanently);
    void changeOne(const Rule &p, bool allow, bool permanently, const std::function<void(const QString &)> &further);
    void end(const QString &error);
    Sit *m_network;
    QTimer m_reading;
    QString m_zone, m_defaults, m_permanentZone, m_error;
    QStringList m_knownServices, m_currentServices, m_permanentServices;
    QList<QStringList> m_currentPorts, m_permanentPorts;
    QVariantList m_services, m_others, m_ports;
    int m_roundNumber = 0, m_waiting = 0;
    bool m_loaded = false, m_isRunning = false, m_working = false;
};
