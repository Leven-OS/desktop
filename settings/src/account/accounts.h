// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "bus.h"
#include <QObject>
#include <QRectF>
#include <QTimer>
#include <QUrl>
#include <QVariantList>

// Users via AccountsService; the password leaves only hashed and is stored nowhere
class Accounts : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loaded MEMBER m_loaded NOTIFY changed)
    Q_PROPERTY(bool is_running MEMBER m_isRunning NOTIFY changed)
    Q_PROPERTY(bool working MEMBER m_working NOTIFY changed)
    // path, uid, login, name, picture, administrator, automatic
    Q_PROPERTY(QVariantMap ja MEMBER m_myself NOTIFY changed)
    Q_PROPERTY(QVariantList others MEMBER m_others NOTIFY changed)
    // A login screen that ignores the service (SDDM) cannot be switched from here
    Q_PROPERTY(bool canBeAutomatic READ canBeAutomatic CONSTANT)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
    Q_PROPERTY(QString message MEMBER m_message NOTIFY changed)
public:
    explicit Accounts(QObject *parent = nullptr);
    static bool canBeAutomatic();
    Q_INVOKABLE QString suggest(const QString &name) const;
    Q_INVOKABLE QString inspectLogin(const QString &name) const;

    Q_INVOKABLE void setLabel(const QString &path, const QString &name);
    // cutout = part of the picture as ratios 0 to 1
    Q_INVOKABLE void setPicture(const QString &path, const QUrl &file, const QRectF &cutout);
    Q_INVOKABLE void removePicture(const QString &path);
    Q_INVOKABLE void setPassword(const QString &path, const QString &secret);
    Q_INVOKABLE void setAdministrator(const QString &path, bool yes);
    Q_INVOKABLE void setAutomatic(const QString &path, bool yes);
    Q_INVOKABLE void add(const QString &name, const QString &login, bool administrator, const QString &secret);
    Q_INVOKABLE void remove(const QString &path, bool eraseFiles);
    Q_INVOKABLE void closeError() { m_error.clear(); m_message.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void again() { m_reading.start(); }
private:
    void load();
    void loadPerson(const QString &path, int roundNumber);
    void build();
    void call(const QString &path, const QString &method_name, const QVariantList &values, const QString &error, const QString &message = {}, const std::function<void(bool)> &then = {});
    void begin();
    void end(const QString &error, const QString &message = {});
    QVariantMap person(const QString &path) const;
    QMap<QString, QVariantMap> m_people;
    QTimer m_reading;
    QVariantMap m_myself;
    QVariantList m_others;
    QString m_error, m_message;
    int m_roundNumber = 0, m_waiting = 0;
    bool m_loaded = false, m_isRunning = false, m_working = false;
};
