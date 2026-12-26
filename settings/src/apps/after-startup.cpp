// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "after-startup.h"
#include <KApplicationTrader>
#include <KConfig>
#include <KConfigGroup>
#include <KDesktopFile>
#include <KService>
#include <QDir>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

static QString myFolder() { return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/autostart"_s; }

static QStringList systemFolders()
{
    QStringList s = QStandardPaths::standardLocations(QStandardPaths::GenericConfigLocation);
    s.removeAll(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation));
    for (auto &c : s)
        c += u"/autostart"_s;
    return s;
}

static QString systemOne(const QString &id)
{
    for (const auto &s : systemFolders())
        if (QFile::exists(s + u'/' + id))
            return s + u'/' + id;
    return {};
}

AfterStartup::AfterStartup(QObject *parent) : QObject(parent)
{
    QDir().mkpath(myFolder());
    m_watcher.addPath(myFolder());
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &AfterStartup::load);
    load();
}

void AfterStartup::load()
{
    m_list.clear();
    QStringList folders = systemFolders();
    folders.prepend(myFolder());
    QStringList seen;
    for (const auto &folder : std::as_const(folders))
        for (const auto &id : QDir(folder).entryList({u"*.desktop"_s}, QDir::Files)) {
            if (seen.contains(id))
                continue;
            seen << id;
            const KDesktopFile f(folder + u'/' + id);
            const auto g = f.desktopGroup();
            const QString pattern = systemOne(id);
            // Desktop components cannot be turned off, shortcuts and password prompts need them
            const KDesktopFile original(pattern.isEmpty() ? f.fileName() : pattern);
            const auto p = original.desktopGroup();
            if (!pattern.isEmpty() && (original.noDisplay() || p.hasKey("X-KDE-autostart-phase") || p.hasKey("X-KDE-autostart-condition") || p.hasKey("X-systemd-skip")
                                    || id.startsWith("org.kde."_L1) || id.startsWith("polkit-"_L1)))
                continue;
            const auto onlyIn = p.readXdgListEntry("OnlyShowIn"), notIn = p.readXdgListEntry("NotShowIn");
            if ((!onlyIn.isEmpty() && !onlyIn.contains(u"KDE"_s)) || notIn.contains(u"KDE"_s))
                continue;
            m_list << QVariantMap{{u"id"_s, id}, {u"label"_s, original.readName()}, {u"description"_s, original.readGenericName().isEmpty() ? original.readComment() : original.readGenericName()}, {u"icon"_s, original.readIcon()},
                                    {u"is_on"_s, !g.readEntry("Hidden", false) && g.readEntry("X-GNOME-Autostart-enabled", true)}, {u"mine"_s, pattern.isEmpty()}};
        }
    std::sort(m_list.begin(), m_list.end(), [](const QVariant &a, const QVariant &b) { return a.toMap()[u"label"_s].toString().localeAwareCompare(b.toMap()[u"label"_s].toString()) < 0; });
    Q_EMIT changed();
}

bool AfterStartup::restore() const { return KConfig(u"ksmserverrc"_s).group(u"General"_s).readEntry("loginMode", u"restorePreviousLogout"_s) == "restorePreviousLogout"_L1; }

void AfterStartup::setRestore(bool yes)
{
    KConfig k(u"ksmserverrc"_s);
    k.group(u"General"_s).writeEntry("loginMode", yes ? "restorePreviousLogout" : "emptySession");
    if (!k.sync())
        return hasFailed();
    Q_EMIT changed();
}

QVariantList AfterStartup::menu() const
{
    QVariantList v;
    const auto everything = KApplicationTrader::query([](const KService::Ptr &s) { return !s->noDisplay(); });
    for (const auto &s : everything)
        if (!std::any_of(m_list.cbegin(), m_list.cend(), [&](const QVariant &r) { return r.toMap()[u"id"_s] == s->storageId(); }))
            v << QVariantMap{{u"id"_s, s->storageId()}, {u"label"_s, s->name()}, {u"description"_s, s->genericName()}, {u"icon"_s, s->icon()}};
    std::sort(v.begin(), v.end(), [](const QVariant &a, const QVariant &b) { return a.toMap()[u"label"_s].toString().localeAwareCompare(b.toMap()[u"label"_s].toString()) < 0; });
    return v;
}

void AfterStartup::hasFailed()
{
    m_error = tr("The change couldn't be saved to the disk.");
    load();
}

void AfterStartup::add(const QString &app)
{
    m_error.clear();
    const auto s = KService::serviceByStorageId(app);
    if (!s)
        return;
    const QString goal = myFolder() + u'/' + s->storageId(), sourceRef = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, s->entryPath());
    if (!QFile::copy(QFile::exists(s->entryPath()) ? s->entryPath() : sourceRef, goal))
        return hasFailed();
    QFile::setPermissions(goal, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther);
    load();
}

void AfterStartup::toggle(const QString &id, bool yes)
{
    m_error.clear();
    const QString mine = myFolder() + u'/' + id;
    // The system file cannot be changed, a user file of the same name overrides it
    if (!QFile::exists(mine)) {
        if (!QFile::copy(systemOne(id), mine))
            return hasFailed();
        QFile::setPermissions(mine, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther);
    }
    KDesktopFile f(mine);
    auto g = f.desktopGroup();
    g.deleteEntry("X-GNOME-Autostart-enabled");
    if (yes)
        g.deleteEntry("Hidden");
    else
        g.writeEntry("Hidden", true);
    if (!f.sync())
        return hasFailed();
    load();
}

void AfterStartup::remove(const QString &id)
{
    m_error.clear();
    if (!QFile::remove(myFolder() + u'/' + id))
        return hasFailed();
    load();
}
