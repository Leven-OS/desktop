// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDateTime>
#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantMap>

// Calendar reminders even with the app closed; events come from leven-calendar-overview
class Reminders : public QObject
{
    Q_OBJECT
    // Events by day: { "2027-01-12": [{ label, spot, allDay, od, do }] }
    Q_PROPERTY(QVariantMap days READ days NOTIFY daysEdited)
    Q_PROPERTY(QString app READ app CONSTANT)
public:
    static QString app() { return QStringLiteral(PROJECT_ID ".calendar"); }
    struct Vec { QString key, label, spot; bool allDay = false; QDateTime when, changed, od, to_; };
    struct Status { QDateTime dismissed, stashed; };
    struct Decision { QList<Vec> ted, missed; };
    static constexpr int Delay = 10 * 60, Memory = 7;
    // What to show now; obsolete ones are marked done
    static Decision decide(const QList<Vec> &things, QHash<QString, Status> &statuses, const QDateTime &ted, bool doNotDisturb);
    // e.g. "Today at 14:30, Clinic"
    static QString description(const Vec &v, const QDateTime &ted);

    Reminders(const QString &folder, const QString &statuses, QObject *parent = nullptr);
    ~Reminders() override;
    QVariantMap days() const { return m_days; }
    void setDoNotDisturb(bool yes);
    Q_INVOKABLE void open_up(const QDate &den) const;
Q_SIGNALS:
    void daysEdited();
private Q_SLOTS:
    void action(uint notification, const QString &whichOne);
    void closed(uint notification, uint proc);
private:
    void load();
    void download();
    void receive(const QByteArray &json);
    void proved();
    void reveal(const QList<Vec> &things, bool missed, const QDateTime &ted);
    void handle(uint notification, bool postpone);
    void save() const;
    const QString m_folder, m_file;
    QList<Vec> m_things;
    QVariantMap m_days;
    QHash<QString, Status> m_statuses;
    struct Revealed { QStringList keyHandler; QDate den; };
    QHash<uint, Revealed> m_revealed;
    QStringList m_onScreen;
    QFileSystemWatcher m_watcher;
    QTimer m_tick, m_readAfter, m_periodic;
    QProcess m_overview, m_downloading;
    QTimer m_toDownload;
    bool m_doNotDisturb = false, m_again = false;
};
