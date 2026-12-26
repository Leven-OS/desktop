// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "tree.h"

// Base of the Internet page: NetworkManager objects and saved networks
class Sit : public QObject
{
    Q_OBJECT
public:
    static Sit *shared();
    static inline const QString Service = QStringLiteral("org.freedesktop.NetworkManager");
    static inline const QString PathBar = QStringLiteral("/org/freedesktop/NetworkManager");
    static inline const QString Devices = QStringLiteral("org.freedesktop.NetworkManager.Device");
    static inline const QString Wireless = QStringLiteral("org.freedesktop.NetworkManager.Device.Wireless");
    static inline const QString AccessPoint = QStringLiteral("org.freedesktop.NetworkManager.AccessPoint");
    static inline const QString SavedLook = QStringLiteral("org.freedesktop.NetworkManager.Settings.Connection");
    static inline const QString IsActive = QStringLiteral("org.freedesktop.NetworkManager.Connection.Active");
    enum ConnectionStatus { Unknown, TurningOn, TurnedOn, TurningOff, TurnedOff };
    enum Kind { Cable = 1, Wifi = 2 };

    const Tree &tree() const { return m_tree; }
    bool loaded() const { return m_tree.loaded() && m_waitingOn == 0; }
    // Saved network path -> its settings by section, without passwords
    const QMap<QString, Partitions> &profiles() const { return m_profiles; }
    // Active connection of the network, empty = not active
    QString is_active(const QString &profile) const;
    uint status(const QString &is_active) const { return m_tree.value(is_active, IsActive, QStringLiteral("State")).toUInt(); }
    QStringList devices(Kind kind) const;
    QString main() const;
    void modify(QObject *who, const QString &profile, const Partitions &newer, const Bus::Answer &done);
    void turn_on(QObject *who, const QString &profile, const QString &devices, const QString &accessPoint, const Bus::Answer &done);
    void turnOff(QObject *who, const QString &is_active, const Bus::Answer &done);
    void erase(QObject *who, const QString &profile, const Bus::Answer &done);
Q_SIGNALS:
    void changed();
    void connection(const QString &is_active, uint status, uint reason);
private Q_SLOTS:
    void connectionChange(uint status, uint reason, const QDBusMessage &message);
    void savedChange(const QDBusMessage &message);
private:
    Sit();
    void loadProfiles();
    void loadProfile(const QString &path);
    Tree m_tree;
    QMap<QString, Partitions> m_profiles;
    QSet<QString> m_known;
    int m_waitingOn = 0;
};
