// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network.h"
#include <QUrl>
#include <QVariantList>

// Saved VPNs: list, toggle, import from a file
class Vpn : public QObject
{
    Q_OBJECT
    // profile, label, kind (WireGuard, OpenVPN…), status (turnedOff, connecting, isOn)
    Q_PROPERTY(QVariantList list MEMBER m_list NOTIFY changed)
    // Adding is done by nmcli, without it the button is hidden
    Q_PROPERTY(bool canAdd READ canAdd CONSTANT)
    Q_PROPERTY(bool adding MEMBER m_adding NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY errorChanged)
public:
    explicit Vpn(QObject *parent = nullptr);
    bool canAdd() const;
    Q_INVOKABLE void toggle(const QString &profile, bool yes);
    Q_INVOKABLE void add(const QUrl &file);
    Q_INVOKABLE void remove(const QString &profile);
    Q_INVOKABLE void closeError() { setError({}); }
Q_SIGNALS:
    void changed();
    void errorChanged();
private:
    void build();
    void setError(const QString &text);
    Sit *m_network;
    QVariantList m_list;
    QString m_error, m_tracked, m_trackedName;
    bool m_adding = false;
};
