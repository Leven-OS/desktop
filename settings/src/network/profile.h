// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network.h"
#include <QTimer>

// Details of one saved network; an address change reverts unless confirmed
class Profile : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString path READ path WRITE setPath NOTIFY changed)
    // Saved Wi-Fi password, empty until asked for
    Q_PROPERTY(QString password MEMBER m_password NOTIFY passwordChanged)
    // label, kind, attached, automatic, metered, manual, address, mask, gateway, dns, current*, mac
    Q_PROPERTY(QVariantMap details MEMBER m_details NOTIFY changed)
    // nothing, isTrying (activating new address), waiting (for confirmation), reverting
    Q_PROPERTY(QString attempt MEMBER m_attempt NOTIFY attemptChanged)
    Q_PROPERTY(int remaining MEMBER m_remaining NOTIFY attemptChanged)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY errorChanged)
public:
    explicit Profile(QObject *parent = nullptr);
    ~Profile() override;
    QString path() const { return m_path; }
    void setPath(const QString &path);
    // Invalid field -> what is wrong, empty = all fine
    Q_INVOKABLE static QVariantMap checkNow(const QVariantMap &address);
    // manual, address, mask, gateway, dns
    Q_INVOKABLE void use_it(const QVariantMap &address);
    Q_INVOKABLE void keep();
    Q_INVOKABLE void showPassword();
    Q_INVOKABLE void hidePassword();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void setMetered(bool yes);
    Q_INVOKABLE void setAutomatic(bool yes);
    Q_INVOKABLE void closeError() { setError({}); }
Q_SIGNALS:
    void changed();
    void attemptChanged();
    void errorChanged();
    void passwordChanged();
private:
    void build();
    void modify(const Partitions &newer, const QString &error);
    void turnOnAgain(bool trial);
    void setAttempt(const QString &attempt, int remaining = 0);
    void setError(const QString &text);
    Sit *m_network;
    // m_historyPos = network of the running attempt, the user may open another meanwhile
    QString m_historyPos;
    QString m_path, m_attempt = QStringLiteral("nothing"), m_error, m_tracked, m_password;
    QVariantMap m_details;
    Partitions m_original;
    QTimer m_countdown;
    int m_remaining = 0;
};
