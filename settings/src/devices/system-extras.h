// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "bus.h"
#include <QObject>
#include <QVariantList>

// Samba folder shares, remote desktop (krdp), Thunderbolt authorization (boltd), UEFI firmware reboot
class SystemExtras : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool hasSamba MEMBER m_hasSamba CONSTANT)
    Q_PROPERTY(QVariantList shares MEMBER m_shares NOTIFY changed)
    Q_PROPERTY(bool hasRemoteDesktop MEMBER m_hasRemoteDesktop CONSTANT)
    Q_PROPERTY(bool remoteDesktop MEMBER m_remoteDesktop NOTIFY changed)
    Q_PROPERTY(QVariantList thunderbolt MEMBER m_thunderbolt NOTIFY changed)
    Q_PROPERTY(bool canRebootFirmware MEMBER m_canRebootFirmware NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit SystemExtras(QObject *parent = nullptr);
    Q_INVOKABLE void addShare(const QString &name, const QString &path, bool writable);
    Q_INVOKABLE void removeShare(const QString &name);
    Q_INVOKABLE void setRemoteDesktop(bool yes);
    Q_INVOKABLE void authorizeThunderbolt(const QString &uid);
    Q_INVOKABLE void rebootToFirmware();
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private:
    void loadShares();
    void loadThunderbolt();
    QVariantList m_shares, m_thunderbolt;
    QString m_error;
    bool m_hasSamba = false, m_hasRemoteDesktop = false, m_remoteDesktop = false, m_canRebootFirmware = false;
};
