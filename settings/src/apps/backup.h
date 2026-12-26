// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QVariantMap>

// Backups are done by the shell, this only mirrors them (see shell/src/backup.h)
class Backups : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap status MEMBER m_status NOTIFY changed)
    Q_PROPERTY(bool loaded MEMBER m_loaded NOTIFY changed)
    Q_PROPERTY(bool available MEMBER m_available NOTIFY changed)
public:
    explicit Backups(QObject *parent = nullptr);
    Q_INVOKABLE void invoke(const QString &method_name, const QVariantList &values = {});
    // Folders must be sent as a string list, QML would pass a list of variants
    Q_INVOKABLE void restore(const QString &backup, const QStringList &folders) { invoke(QStringLiteral("restore"), {backup, folders}); }
    Q_INVOKABLE void take_over(const QStringList &origin) { invoke(QStringLiteral("take_over"), {origin}); }
    Q_INVOKABLE void open_up();
    Q_INVOKABLE void openFile(const QString &path);
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void arrived(const QString &status);
private:
    QVariantMap m_status;
    bool m_loaded = false, m_available = false;
};
