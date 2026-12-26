// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "bus.h"
#include <QObject>
#include <QVariantList>

// What is inside the computer and its name
class Computer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool canRename MEMBER m_isRunning NOTIFY changed)
    Q_PROPERTY(QString name MEMBER m_name NOTIFY changed)
    Q_PROPERTY(QString networkName MEMBER m_networkHostname NOTIFY changed)
    // [label, value]
    Q_PROPERTY(QVariantList hardwareParts MEMBER m_hardwareParts NOTIFY changed)
    Q_PROPERTY(QVariantList version MEMBER m_version NOTIFY changed)
    // label, spot, total, is_vacant (texts), ratio used 0–1
    Q_PROPERTY(QVariantList drives MEMBER m_drives NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit Computer(QObject *parent = nullptr);
    // "Janin notebook" -> janin-notebook
    Q_INVOKABLE static QString forNetwork(const QString &name);
    Q_INVOKABLE void restore();
    Q_INVOKABLE void rename(const QString &name);
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void load();
private:
    void build();
    struct Detected { QString processor; int cores = 0; qulonglong memory = 0; QStringList graphicsList; QVariantList drives; QString system; };
    static Detected detect();
    static QStringList graphicsCards();
    QVariantMap m_hostnameInfo;
    Detected m_detected;
    QString m_name, m_networkHostname, m_error;
    QVariantList m_hardwareParts, m_version, m_drives;
    bool m_isRunning = false;
};
