// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network.h"
#include <QVariantList>

// Wi-Fi and cable: network list and connecting
class Internet : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loaded READ loaded NOTIFY changed)
    Q_PROPERTY(bool is_running READ is_running NOTIFY changed)
    Q_PROPERTY(bool hasWifi READ hasWifi NOTIFY changed)
    Q_PROPERTY(bool wifi READ wifi NOTIFY changed)
    // Hardware switch or Airplane mode
    Q_PROPERTY(bool wifiDenied READ wifiDenied NOTIFY changed)
    // label, strength 0–100, protection none/secret/company/former, status nothing/savedLook/connecting/attached
    Q_PROPERTY(QVariantList site MEMBER m_networks NOTIFY changed)
    // devices, label, profile, status (disconnected, switchedOff, connecting, attached)
    Q_PROPERTY(QVariantList cables MEMBER m_cables NOTIFY changed)
    Q_PROPERTY(QString waitingOn MEMBER m_waitingOn NOTIFY changed)
    Q_PROPERTY(bool hotspotActive MEMBER m_hotspotActive NOTIFY changed)
    Q_PROPERTY(QString hotspotName MEMBER m_hotspotName NOTIFY changed)
    Q_PROPERTY(QString hotspotPassword MEMBER m_hotspotPassword NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY errorChanged)
public:
    explicit Internet(QObject *parent = nullptr);
    bool loaded() const { return m_network->loaded(); }
    bool is_running() const { return m_network->tree().is_running(); }
    bool hasWifi() const { return !m_network->devices(Sit::Wifi).isEmpty(); }
    bool wifi() const { return m_network->tree().value(Sit::PathBar, Sit::Service, QStringLiteral("WirelessEnabled")).toBool(); }
    bool wifiDenied() const { return !m_network->tree().value(Sit::PathBar, Sit::Service, QStringLiteral("WirelessHardwareEnabled")).toBool(); }

    Q_INVOKABLE void toggleWifi(bool yes);
    Q_INVOKABLE void search();
    Q_INVOKABLE void attach(const QString &label, const QString &secret = {});
    Q_INVOKABLE void connectHidden(const QString &label, const QString &protection, const QString &secret);
    Q_INVOKABLE void connectEnterprise(const QString &label, const QString &eap, const QString &identity, const QString &password, const QString &anonymousIdentity, const QString &domainMatch);
    Q_INVOKABLE void startHotspot(const QString &name, const QString &password);
    Q_INVOKABLE void stopHotspot();
    Q_INVOKABLE void connectCable(const QString &devices);
    Q_INVOKABLE void disconnect(const QString &profile);
    Q_INVOKABLE void forget(const QString &profile);
    Q_INVOKABLE void closeError() { setError({}); }
Q_SIGNALS:
    void changed();
    void errorChanged();
    void wrongPassword(const QString &label);
private:
    void build();
    QVariantList buildNetworks() const;
    QVariantList buildCables() const;
    void establish(const QString &label, const QString &protection, const QString &secret, const QString &accessPoint, bool hiddenOne);
    void remember(const QString &devices);
    void track(const QString &is_active, const QString &newProfile);
    void turnedOut(const QString &is_active, uint status, uint reason);
    void hasFailed(const QString &proc);
    void setError(const QString &text);
    static Partitions passwordPartition(const QString &protection, const QString &secret);
    Sit *m_network;
    QVariantList m_networks, m_cables;
    QString m_waitingOn, m_error, m_hotspotProfile, m_hotspotName, m_hotspotPassword;
    bool m_hotspotActive = false;
    // Connection in progress: watched, newly created, and where to return
    QString m_tracked, m_fresh, m_before, m_previousDevice;
};
