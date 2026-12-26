// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QFileSystemWatcher>
#include <QObject>
#include <QVariantList>

// Autostart after login: .desktop files in ~/.config/autostart and /etc/xdg/autostart
class AfterStartup : public QObject
{
    Q_OBJECT
    // id (file name), label, description, icon, is_on, mine (added by the user, removable)
    Q_PROPERTY(QVariantList list MEMBER m_list NOTIFY changed)
    Q_PROPERTY(bool restore READ restore WRITE setRestore NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit AfterStartup(QObject *parent = nullptr);
    bool restore() const;
    void setRestore(bool yes);
    Q_INVOKABLE QVariantList menu() const;
    Q_INVOKABLE void add(const QString &app);
    Q_INVOKABLE void toggle(const QString &id, bool yes);
    Q_INVOKABLE void remove(const QString &id);
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private:
    void load();
    void hasFailed();
    QVariantList m_list;
    QString m_error;
    QFileSystemWatcher m_watcher;
};
