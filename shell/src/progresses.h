// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCall>
#include <QDBusServiceWatcher>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

// Per-app progress from the LauncherEntry signal, drawn as a strip on the panel icon
class Progresses : public QObject
{
    Q_OBJECT
    // App name without .desktop -> 0 to 1, idle apps are absent
    Q_PROPERTY(QVariantMap ratios READ ratios NOTIFY changed)
public:
    explicit Progresses(QObject *parent = nullptr) : QObject(parent)
    {
        auto s = QDBusConnection::sessionBus();
        s.connect({}, {}, QStringLiteral("com.canonical.Unity.LauncherEntry"), QStringLiteral("Update"), this, SLOT(receive(QDBusMessage)));
        m_watcher.setConnection(s);
        m_watcher.setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
        connect(&m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this](const QString &who) {
            m_watcher.removeWatchedService(who);
            const auto theirFile = m_who.keys(who);
            for (const QString &id : theirFile)
                apply(id, -1);
        });
    }
    QVariantMap ratios() const { return m_ratios; }
public Q_SLOTS:
    void receive(const QDBusMessage &z)
    {
        const auto a = z.arguments();
        if (a.size() < 2)
            return;
        QString id = a[0].toString();
        if (!id.startsWith(QLatin1String("application://")))
            return;
        id.remove(0, 14);
        if (id.endsWith(QLatin1String(".desktop")))
            id.chop(8);
        const QVariantMap v = qdbus_cast<QVariantMap>(a[1]);
        // A message may carry only what changed
        const bool je = v.value(QStringLiteral("progress-visible"), m_ratios.contains(id)).toBool();
        const double ratio = v.value(QStringLiteral("progress"), m_ratios.value(id, 0.0)).toDouble();
        if (je) {
            m_who[id] = z.service();
            m_watcher.addWatchedService(z.service());
        }
        apply(id, je ? qBound(0.0, ratio, 1.0) : -1);
    }
Q_SIGNALS:
    void changed();
private:
    void apply(const QString &id, double ratio)
    {
        if (ratio < 0 ? !m_ratios.contains(id) : m_ratios.contains(id) && m_ratios[id].toDouble() == ratio)
            return;
        if (ratio < 0) {
            m_ratios.remove(id);
            m_who.remove(id);
        } else {
            m_ratios[id] = ratio;
        }
        Q_EMIT changed();
    }
    QVariantMap m_ratios;
    QHash<QString, QString> m_who;
    QDBusServiceWatcher m_watcher;
};

// Daily check for newer app versions in Obchod, even if never opened
class DailyCheck : public QObject
{
    Q_OBJECT
public:
    explicit DailyCheck(QObject *parent = nullptr) : QObject(parent)
    {
        m_tick.setTimerType(Qt::VeryCoarseTimer);
        m_tick.setInterval(3 * 3600 * 1000);
        connect(&m_tick, &QTimer::timeout, this, &DailyCheck::time);
        m_tick.start();
        m_then.setSingleShot(true);
        m_then.setInterval(20 * 60'000);
        connect(&m_then, &QTimer::timeout, this, &DailyCheck::time);
        const int trial = qEnvironmentVariableIntValue("LEVEN_TRIAL_CHECKSUM");
        QTimer::singleShot(trial > 0 ? trial : 120'000, this, &DailyCheck::time);
    }
    // Retry in twenty minutes; one shared timer for panels on all monitors
    Q_INVOKABLE void stash() { m_then.start(); }
    Q_INVOKABLE void say()
    {
        const QString s = QStringLiteral(PROJECT_ID ".Installation");
        auto z = QDBusMessage::createMethodCall(s, QStringLiteral("/Installation"), s, QStringLiteral("checkNow"));
        z.setArguments({false});
        QDBusConnection::sessionBus().asyncCall(z);
    }
Q_SIGNALS:
    void time();
private:
    QTimer m_tick, m_then;
};
