// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "bus.h"
#include <QObject>
#include <QStringList>

// Fingerprint enrollment via fprintd over system D-Bus; hidden when no reader exists
class Fingerprint : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool hasReader MEMBER m_hasReader NOTIFY changed)
    Q_PROPERTY(QStringList enrolled MEMBER m_enrolled NOTIFY changed)
    Q_PROPERTY(bool enrolling MEMBER m_enrolling NOTIFY changed)
    Q_PROPERTY(QString status MEMBER m_status NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit Fingerprint(QObject *parent = nullptr);
    Q_INVOKABLE void enroll(const QString &finger = QStringLiteral("right-index-finger"));
    Q_INVOKABLE void cancelEnroll();
    Q_INVOKABLE void clearAll();
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void onEnrollStatus(const QString &result, bool done);
private:
    void load();
    void loadEnrolled();
    QString m_devicePath, m_status, m_error;
    QStringList m_enrolled;
    bool m_hasReader = false, m_enrolling = false;
};
