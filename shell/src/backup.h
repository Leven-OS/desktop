// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <functional>

class Drives;
class QProcess;

// Backups to an external disk: watches the disk, runs leven-backup, reports the result
class Backups : public QObject
{
    Q_OBJECT
public:
    explicit Backups(Drives *drives, QObject *parent = nullptr);
    // Is a backup due? Times in the future (wrong clock) mean yes
    static bool isTime(const QDateTime &isComplete, const QDateTime &attempt, const QDateTime &ted, bool pluggedIn);
public Q_SLOTS:
    // Everything Settings shows, as JSON; the change signal carries the same
    Q_SCRIPTABLE QString status() const;
    Q_SCRIPTABLE void turn_on(const QString &volume);
    Q_SCRIPTABLE void turnOff();
    Q_SCRIPTABLE void backUp(bool erasedOnPurpose);
    Q_SCRIPTABLE void stopPlayback();
    Q_SCRIPTABLE void setFolder(const QString &path, bool yes);
    Q_SCRIPTABLE void addFolder(const QString &path);
    Q_SCRIPTABLE void removeFolder(const QString &path);
    Q_SCRIPTABLE void find(const QString &volume);
    // folders = folder names in the backup as returned by find
    Q_SCRIPTABLE void restore(const QString &backup, const QStringList &folders);
    // Old computer folder: preview first, then take selected pieces (their origin)
    Q_SCRIPTABLE void browse(const QString &folder);
    Q_SCRIPTABLE void take_over(const QStringList &origin);
    Q_SCRIPTABLE void closeError();
    // Ejecting: "is_running" = wait, "incomplete" = free but backup incomplete, "" = free
    Q_SCRIPTABLE QString release(const QString &path);
private Q_SLOTS:
    void action(uint notification, const QString &key);
private:
    using Done = std::function<void(const QJsonObject &)>;
    void drivesChanged();
    void schedule(bool pluggedIn);
    void remind();
    // Mounts the volume, runs a program on it, calls done; empty volume = no mount
    void doWork(const QString &work, const QString &volume, const std::function<QStringList(const QString &path)> &arguments, const Done &done);
    QString volumeWith(const QString &path) const;
    static QString oldFolder();
    static QString calendarFolder();
    void afterTakeover(QJsonObject v);
    void afterBackup(const QJsonObject &v);
    void supplementFolders();
    QVariantMap disk() const;
    bool is_on() const { return !m_options[QLatin1String("uuid")].toString().isEmpty(); }
    QString number() const;
    void save();
    void report();
    void notify(const QString &kind, const QString &text, const QString &body, bool persistent);
    Drives *m_drives;
    QProcess *m_process = nullptr;
    QJsonObject m_options, m_status;
    QJsonArray m_progress, m_found;
    QJsonObject m_recovery, m_overview, m_takeover;
    QString m_work, m_error, m_path;
    QTimer m_tick, m_report;
    uint m_notification = 0;
    bool m_hadSelection = false, m_idleTime = false, m_interrupted = false;
};
