// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "desktop.h"
#include "looks.h"
#include <KConfigGroup>
#include <KDesktopFile>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

Environment::Environment(QObject *parent)
    : QObject(parent)
{
    QStringList installed;
    for (const auto &folder : QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, u"wayland-sessions"_s, QStandardPaths::LocateDirectory)) {
        for (const auto &file : QDir(folder).entryInfoList({u"*.desktop"_s}, QDir::Files, QDir::Name)) {
            const KDesktopFile d(file.filePath());
            const QString id = file.completeBaseName();
            const auto group = d.desktopGroup();
            if (installed.contains(id) || d.noDisplay() || group.readEntry("Hidden", false) || !d.tryExec())
                continue;
            installed << id;
            m_list << QVariantMap{{u"id"_s, id}, {u"name"_s, d.readName()}, {u"command"_s, group.readEntry("Exec")}, {u"names"_s, group.readEntry("DesktopNames").replace(u';', u':')}};
        }
    }
    const QString latest = QSettings(u"greeter"_s).value(u"desktop"_s).toString();
    for (const auto &id : {latest, QStringLiteral(PROJECT_ID), installed.value(0)}) {
        if (installed.contains(id)) {
            m_pickedOnes = id;
            break;
        }
    }
    QFile f(qEnvironmentVariable("LEVEN_GREETER", QStringLiteral("/etc/" PROJECT_ID "/greeter.json")));
    const QString root = qEnvironmentVariable("LEVEN_ROOT");
    if (f.open(QIODevice::ReadOnly))
        m_look = Looks::look(root, QJsonDocument::fromJson(f.readAll()).object()[u"design"_s].toString());
    // An unknown or broken look must not leave a blank screen
    if (m_look.isEmpty())
        m_look = Looks::look(root, u"centered"_s);
}

QVariantMap Environment::chosen() const
{
    for (const auto &p : m_list) {
        if (p.toMap()[u"id"_s] == m_pickedOnes)
            return p.toMap();
    }
    return {};
}

QStringList Environment::command() const
{
    auto parts = QProcess::splitCommand(chosen()[u"command"_s].toString());
    parts.removeIf([](const QString &c) { return c.size() == 2 && c[0] == u'%'; });
    return parts;
}

QStringList Environment::variables() const
{
    const QString names = chosen()[u"names"_s].toString();
    QStringList p{u"XDG_SESSION_TYPE=wayland"_s, u"XDG_SESSION_DESKTOP="_s + m_pickedOnes};
    if (!names.isEmpty())
        p << u"XDG_CURRENT_DESKTOP="_s + (names.endsWith(u':') ? names.chopped(1) : names);
    return p;
}

void Environment::remember() const
{
    QSettings(u"greeter"_s).setValue(u"desktop"_s, m_pickedOnes);
}
