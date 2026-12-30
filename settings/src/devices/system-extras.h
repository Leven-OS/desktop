// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "bus.h"
#include <QObject>
#include <QUrl>
#include <QVariantList>

// Folder sharing with Windows (Samba), Thunderbolt authorization (boltd), restart into firmware setup
class SystemExtras : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool hasSharing MEMBER m_hasSharing CONSTANT)
    Q_PROPERTY(QVariantList shares MEMBER m_shares NOTIFY changed)
    Q_PROPERTY(bool sharingBusy MEMBER m_sharingBusy NOTIFY changed)
    Q_PROPERTY(QString address MEMBER m_address CONSTANT)
    Q_PROPERTY(QString user MEMBER m_user CONSTANT)
    Q_PROPERTY(QVariantList thunderbolt MEMBER m_thunderbolt NOTIFY changed)
    Q_PROPERTY(bool canRebootFirmware MEMBER m_canRebootFirmware NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit SystemExtras(QObject *parent = nullptr);
    Q_INVOKABLE void addShare(const QUrl &folder, const QString &password, bool writable);
    Q_INVOKABLE void removeShare(const QString &name);
    Q_INVOKABLE void authorizeThunderbolt(const QString &uid);
    Q_INVOKABLE void rebootToFirmware();
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private:
    void administer(const QStringList &arguments, const QByteArray &input);
    void loadShares();
    void loadThunderbolt();
    QVariantList m_shares, m_thunderbolt;
    QString m_error, m_address, m_user;
    bool m_hasSharing = false, m_sharingBusy = false, m_canRebootFirmware = false;
};
