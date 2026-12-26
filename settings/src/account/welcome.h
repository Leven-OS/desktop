// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantList>

// The login screen; always read from the actual system setting
class Welcome : public QObject
{
    Q_OBJECT
    // centered, household, or id of a custom style
    Q_PROPERTY(QString design MEMBER m_design NOTIFY changed)
    Q_PROPERTY(bool ours MEMBER m_ours NOTIFY changed)
    // Name of a foreign login screen, empty = unknown
    Q_PROPERTY(QString foreign MEMBER m_foreign NOTIFY changed)
    // Added styles: id, label, arrangement, background_mode, darkening
    Q_PROPERTY(QVariantList custom MEMBER m_custom NOTIFY changed)
    // Our login screen is installed but not in use
    Q_PROPERTY(bool canTurnOn MEMBER m_canTurnOn NOTIFY changed)
    Q_PROPERTY(bool working MEMBER m_working NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit Welcome(QObject *parent = nullptr);
    Q_INVOKABLE void choose(const QString &design);
    Q_INVOKABLE void add(const QUrl &picture, const QString &label, const QString &arrangement, int darkening);
    Q_INVOKABLE void modify(const QString &id, const QString &label, const QString &arrangement, int darkening) { launch({QStringLiteral("modify"), id, label, arrangement, QString::number(darkening)}); }
    Q_INVOKABLE void remove(const QString &id) { launch({QStringLiteral("remove"), id}); }
    Q_INVOKABLE void turn_on() { launch({QStringLiteral("turn_on")}); }
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private:
    void load();
    void launch(const QStringList &co, const QByteArray &input = {});
    QVariantList m_custom;
    QString m_root, m_design, m_foreign, m_error;
    bool m_ours = false, m_canTurnOn = false, m_working = false;
    QFileSystemWatcher m_watcher;
    QTimer m_again;
};
