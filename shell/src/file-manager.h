// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <KIO/ApplicationLauncherJob>
#include <KIO/OpenUrlJob>
#include <KService>
#include <QDBusConnection>
#include <QMap>
#include <QObject>
#include <QUrl>

// "Show in folder" (org.freedesktop.FileManager1), held by the panel, opens Soubory
class FileManager : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.FileManager1")
public:
    explicit FileManager(QObject *parent = nullptr) : QObject(parent)
    {
        auto s = QDBusConnection::sessionBus();
        s.registerObject(QStringLiteral("/org/freedesktop/FileManager1"), this, QDBusConnection::ExportScriptableSlots);
        s.registerService(QStringLiteral("org.freedesktop.FileManager1"));
    }
    static QMap<QString, QList<QUrl>> byFolders(const QStringList &addresses)
    {
        QMap<QString, QList<QUrl>> v;
        for (const auto &a : addresses)
            if (const QUrl u(a); u.isLocalFile())
                v[u.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash).toLocalFile()] << u;
        return v;
    }
public Q_SLOTS:
    Q_SCRIPTABLE void ShowItems(const QStringList &addresses, const QString &marker)
    {
        const auto v = byFolders(addresses);
        int wins = 0;
        for (const auto &files : v)
            if (++wins <= MaxKept)
                open_up(files, marker);
    }
    Q_SCRIPTABLE void ShowFolders(const QStringList &addresses, const QString &marker)
    {
        for (const auto &a : addresses.mid(0, MaxKept))
            if (const QUrl u(a); u.isLocalFile())
                open_up({u}, marker);
    }
    Q_SCRIPTABLE void ShowItemProperties(const QStringList &addresses, const QString &marker) { ShowItems(addresses, marker); }
private:
    static constexpr int MaxKept = 5;
    static void open_up(const QList<QUrl> &co, const QString &marker)
    {
        const auto s = KService::serviceByDesktopName(QStringLiteral(PROJECT_ID ".files"));
        if (!s) {
            (new KIO::OpenUrlJob(co.first().adjusted(QUrl::RemoveFilename)))->start();
            return;
        }
        auto *u = new KIO::ApplicationLauncherJob(s);
        u->setUrls(co);
        u->setStartupId(marker.toUtf8());
        u->start();
    }
};
