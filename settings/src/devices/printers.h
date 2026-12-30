// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <functional>

// Printers via CUPS commands; CUPS finds network and USB printers itself
class Printers : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loaded MEMBER m_loaded NOTIFY changed)
    Q_PROPERTY(bool is_running MEMBER m_isRunning NOTIFY changed)
    Q_PROPERTY(bool isSearching MEMBER m_isSearching NOTIFY changed)
    Q_PROPERTY(QVariantList list MEMBER m_list NOTIFY changed)
    Q_PROPERTY(QString defaults MEMBER m_defaults NOTIFY changed)
    Q_PROPERTY(QVariantList queue MEMBER m_queue NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
    Q_PROPERTY(QString beingTested MEMBER m_beingTested NOTIFY changed)
public:
    explicit Printers(QObject *parent = nullptr);
    Q_INVOKABLE void track(bool yes);
    Q_INVOKABLE void load();
    Q_INVOKABLE void setDefault(const QString &id);
    Q_INVOKABLE void tryOut(const QString &id);
    Q_INVOKABLE void addManual(const QString &name, const QString &uri);
    Q_INVOKABLE void cancel(const QString &job);
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private:
    void launch(const QString &program, const QStringList &arguments, const std::function<void(bool, const QString &)> &done);
    void loadQueue();
    QTimer m_setupTicker;
    QVariantList m_list, m_queue;
    QString m_defaults, m_error, m_beingTested;
    bool m_loaded = false, m_isRunning = false, m_isSearching = false;
};
