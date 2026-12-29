// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "permissions.h"
#include "appimage.h"
#include "deb.h"
#include "debplan.h"
#include "installed.h"
#include "windows.h"
#include <KIO/ApplicationLauncherJob>
#include <KService>
#include <QCollator>
#include <QCoreApplication>
#include <QFileInfo>
#include <QFile>
#include <QProcess>
#include <QPointer>
#include <QSet>
#include <QStandardPaths>
#include <QThreadPool>
#include <algorithm>

using namespace Qt::StringLiterals;

static const QList<std::pair<QString, QString>> &folders()
{
    static const QList<std::pair<QString, QString>> s{{u"docs"_s, u"xdg-documents"_s}, {u"pictures"_s, u"xdg-pictures"_s}, {u"music"_s, u"xdg-music"_s}, {u"videos"_s, u"xdg-videos"_s}, {u"downloads"_s, u"xdg-download"_s}, {u"area"_s, u"xdg-desktop"_s}};
    return s;
}
// "home:ro" -> "home"
static QString name(const QString &s) { return s.section(u':', 0, 0); }
// Grants access to all user data: home, whole computer, mounted disks
static bool isEverything(const QString &s)
{
    static const QStringList v{u"host"_s, u"host-root"_s, u"home"_s, u"~"_s, u"/"_s, u"/home"_s, u"/media"_s, u"/run/media"_s, u"/mnt"_s};
    return v.contains(name(s));
}
static bool isInFolder(const QString &s, const QString &folder) { return name(s) == folder || s.startsWith(folder + u'/'); }

void Access::Layers::add(const QByteArray &contents)
{
    const auto merge = [](QStringList &destination, const QStringList &co) {
        for (const QString &x : co) {
            const bool gone = x.startsWith(u'!');
            const QString whole = gone ? x.mid(1) : x, j = name(whole);
            if (gone && whole == "host:reset"_L1)
                destination.clear();
            destination.removeIf([&j](const QString &y) { return name(y) == j; });
            if (!gone && !whole.isEmpty())
                destination << whole;
        }
    };
    QString partition;
    for (const auto &line : QString::fromUtf8(contents).split(u'\n')) {
        const QString r = line.trimmed();
        if (r.startsWith(u'[')) {
            partition = r;
            continue;
        }
        const QString key = r.section(u'=', 0, 0).trimmed(), value = r.section(u'=', 1).trimmed();
        if (partition == "[Session Bus Policy]"_L1 && !key.startsWith(u'#')) {
            bus.removeAll(key);
            if (value == "talk"_L1 || value == "own"_L1)
                bus << key;
        }
        if (partition != "[Context]"_L1)
            continue;
        const QStringList co = value.split(u';', Qt::SkipEmptyParts);
        if (key == "filesystems"_L1)
            merge(files, co);
        else if (key == "sockets"_L1)
            merge(sockets, co);
        else if (key == "devices"_L1)
            merge(devices, co);
        else if (key == "shared"_L1)
            merge(sharedWith, co);
    }
}

QStringList Access::Layers::permissions() const
{
    QStringList v;
    static const QStringList ven{u"org.freedesktop.Flatpak"_s, u"org.freedesktop.systemd1"_s, u"org.freedesktop.*"_s, u"org.*"_s, u"*"_s};
    if (sockets.contains(u"session-bus"_s) || std::any_of(ven.cbegin(), ven.cend(), [this](const QString &x) { return bus.contains(x); }))
        v << u"system"_s;
    if (std::any_of(files.cbegin(), files.cend(), isEverything))
        v << u"files"_s;
    for (const auto &[permission, folder] : folders())
        if (std::any_of(files.cbegin(), files.cend(), [&s = folder](const QString &x) { return isInFolder(x, s); }))
            v << permission;
    if (sharedWith.contains(u"network"_s))
        v << u"internet"_s;
    if (sockets.contains(u"pulseaudio"_s) || files.contains(u"xdg-run/pipewire-0"_s))
        v << u"sound"_s;
    if (devices.contains(u"all"_s))
        v << u"devices"_s;
    if (sockets.contains(u"cups"_s))
        v << u"printing"_s;
    return v;
}

QStringList Access::change(const QString &permission, bool yes, const Layers &ted, const Layers &originally)
{
    QStringList a;
    const auto paths = [&](const auto &belongs, const QStringList &base, const QStringList &alwaysRemoved) {
        QStringList hadPermissions;
        std::copy_if(originally.files.cbegin(), originally.files.cend(), std::back_inserter(hadPermissions), belongs);
        if (yes) {
            for (const auto &x : hadPermissions.isEmpty() ? base : hadPermissions)
                a << u"--filesystem="_s + x;
            return;
        }
        QSet<QString> gone(alwaysRemoved.cbegin(), alwaysRemoved.cend());
        for (const auto &x : ted.files + hadPermissions)
            if (belongs(x))
                gone << name(x);
        QStringList r(gone.cbegin(), gone.cend());
        r.sort();
        for (const auto &x : std::as_const(r))
            a << u"--nofilesystem="_s + x;
    };
    if (permission == "internet"_L1)
        a << (yes ? u"--share=network"_s : u"--unshare=network"_s);
    else if (permission == "sound"_L1) {
        a << (yes ? u"--socket=pulseaudio"_s : u"--nosocket=pulseaudio"_s);
        if (originally.files.contains(u"xdg-run/pipewire-0"_s) || ted.files.contains(u"xdg-run/pipewire-0"_s))
            a << (yes ? u"--filesystem=xdg-run/pipewire-0"_s : u"--nofilesystem=xdg-run/pipewire-0"_s);
    } else if (permission == "devices"_L1) {
        a << (yes ? u"--device=all"_s : u"--nodevice=all"_s);
        if (!yes)
            a << u"--device=dri"_s;
    } else if (permission == "printing"_L1)
        a << (yes ? u"--socket=cups"_s : u"--nosocket=cups"_s);
    else if (permission == "files"_L1)
        paths(isEverything, {u"home"_s}, {u"home"_s, u"host"_s});
    else
        for (const auto &[p, folder] : folders())
            if (p == permission)
                paths([&s = folder](const QString &x) { return isInFolder(x, s); }, {folder}, {folder});
    return a;
}

static QByteArray contents(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
static QString personalFolder() { return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/flatpak"_s; }
static QString common() { return qEnvironmentVariable("FLATPAK_SYSTEM_DIR", u"/var/lib/flatpak"_s); }

static Access::Layers layers(const QString &id, bool withChanges)
{
    Access::Layers v;
    const QString details = u"/app/"_s + id + u"/current/active/metadata"_s;
    const QByteArray a = contents(personalFolder() + details);
    v.add(a.isEmpty() ? contents(common() + details) : a);
    if (withChanges)
        for (const auto &d : {common(), personalFolder()})
            for (const auto &co : {u"global"_s, id})
                v.add(contents(d + u"/overrides/"_s + co));
    return v;
}

Access::Access(QObject *parent) : QObject(parent) { load(); }

void Access::load()
{
    QVariantList v;
    QSet<QString> appimage, hadDraft;
    QHash<QString, QString> packaged;
    for (const auto &a : AppImage::list())
        appimage << a.id;
    for (const auto &p : Deb::list())
        for (const auto &x : p.entries)
            packaged.insert(QFileInfo(x.launcher).completeBaseName(), u"deb:"_s + p.id);
    // A Windows program may have several menu entries but one set of permissions
    for (const auto &p : Windows::list())
        v << QVariantMap{{u"id"_s, u"windows:"_s + p.id}, {u"label"_s, p.label}, {u"icon"_s, p.icon()}, {u"kind"_s, u"windows"_s}, {u"store"_s, u"windows:"_s + p.id}};
    for (const auto &s : KService::allServices()) {
        const QString id = s->desktopEntryName();
        const QString flatpak = s->property<QString>(u"X-Flatpak"_s);
        const QString key = flatpak.isEmpty() ? id : flatpak;
        if (!s->isApplication() || s->noDisplay() || !s->showInCurrentDesktop() || id.startsWith("windows-"_L1) || hadDraft.contains(key))
            continue;
        hadDraft << key;
        const QString kind = !flatpak.isEmpty() ? u"flatpak"_s : appimage.contains(id) ? u"appimage"_s : u"system"_s;
        v << QVariantMap{{u"id"_s, key}, {u"label"_s, s->name()}, {u"icon"_s, s->icon()}, {u"kind"_s, kind}, {u"store"_s, packaged.value(id, kind == "system"_L1 ? QString() : key)}, {u"launcher"_s, id}};
    }
    const QCollator c;
    std::sort(v.begin(), v.end(), [&c](const QVariant &a, const QVariant &b) { return c.compare(a.toMap()[u"label"_s].toString(), b.toMap()[u"label"_s].toString()) < 0; });
    m_list = v;
    Q_EMIT listChanged();
    describe();
}

// Package of each system app, asked in the background
void Access::describe()
{
    QThreadPool::globalInstance()->start([ja = QPointer(this), apps = Installed::collect()]() mutable {
        Installed::describe(apps);
        QMetaObject::invokeMethod(qApp, [ja, apps] {
            if (!ja)
                return;
            QHash<QString, Installed::App> known;
            for (const auto &a : apps)
                known.insert(a.id, a);
            for (auto &x : ja->m_list) {
                auto m = x.toMap();
                const auto a = known.constFind(m[u"launcher"_s].toString());
                if (a == known.cend() || m[u"kind"_s] != "system"_L1)
                    continue;
                if (a->package.isEmpty() && !a->kind.isEmpty()) {
                    m[u"kind"_s] = a->kind;
                    if (Installed::isRemovable(*a))
                        m[u"store"_s] = u"byhand:"_s + a->id;
                }
                if (!a->package.isEmpty())
                    m.insert({{u"store"_s, u"apt:"_s + a->package}, {u"version"_s, a->version}, {u"system"_s, a->system}, {u"protect"_s, Deb::isSystemPart(a->package)}});
                x = m;
                if (ja->m_revealed[u"id"_s] == m[u"id"_s]) {
                    ja->m_revealed.insert(m);
                    Q_EMIT ja->changed();
                }
            }
            // AppImage files without a menu entry
            for (const auto &a : apps)
                if (a.id.startsWith(u'/'))
                    ja->m_list << QVariantMap{{u"id"_s, a.id}, {u"label"_s, a.label}, {u"icon"_s, a.icon}, {u"kind"_s, a.kind}, {u"launcher"_s, a.id},
                                              {u"store"_s, Installed::isRemovable(a) ? u"byhand:"_s + a.id : QString()}};
            const QCollator c;
            std::sort(ja->m_list.begin(), ja->m_list.end(), [&c](const QVariant &a, const QVariant &b) { return c.compare(a.toMap()[u"label"_s].toString(), b.toMap()[u"label"_s].toString()) < 0; });
            Q_EMIT ja->listChanged();
        }, Qt::QueuedConnection);
    });
}

void Access::removeInStore()
{
    const QString id = m_revealed[u"store"_s].toString();
    if (!id.isEmpty() && !QProcess::startDetached(u"leven-store"_s, {u"remove:"_s + id})) {
        m_error = tr("The App Store couldn't be opened.");
        Q_EMIT changed();
    }
}

void Access::openApp() const
{
    Installed::open(m_revealed[u"launcher"_s].toString());
}

void Access::reveal(const QString &id)
{
    for (const auto &x : std::as_const(m_list))
        if (const auto m = x.toMap(); m[u"id"_s] == id) {
            m_revealed = m;
            m_error.clear();
            return restore();
        }
}

void Access::restore()
{
    const QString id = m_revealed[u"id"_s].toString(), kind = m_revealed[u"kind"_s].toString();
    QStringList smi, wanted;
    if (kind == "flatpak"_L1) {
        smi = layers(id, true).permissions();
        wanted = layers(id, false).permissions();
    } else if (kind == "windows"_L1) {
        smi = Windows::find(id.mid(8)).permissions;
        wanted = Windows::DEFAULT_PERMISSIONS;
    }
    m_revealed.insert({{u"smi"_s, smi}, {u"wanted"_s, wanted}, {u"changed"_s, QSet<QString>(smi.cbegin(), smi.cend()) != QSet<QString>(wanted.cbegin(), wanted.cend())}});
    Q_EMIT changed();
}

void Access::apply(const QString &permission, bool yes)
{
    const QString id = m_revealed[u"id"_s].toString();
    if (m_revealed[u"kind"_s] == "windows"_L1) {
        QStringList p = Windows::find(id.mid(8)).permissions;
        p.removeAll(permission);
        if (yes)
            p << permission;
        if (!Windows::setPermissions(id.mid(8), p))
            m_error = tr("The change wasn't saved. Try it again.");
        return restore();
    }
    if (m_revealed[u"kind"_s] == "flatpak"_L1)
        flatpak(QStringList{u"override"_s, u"--user"_s} + change(permission, yes, layers(id, true), layers(id, false)) << id);
}

void Access::undo()
{
    const QString id = m_revealed[u"id"_s].toString();
    if (m_revealed[u"kind"_s] == "windows"_L1) {
        if (!Windows::setPermissions(id.mid(8), Windows::DEFAULT_PERMISSIONS))
            m_error = tr("The change wasn't saved. Try it again.");
        return restore();
    }
    if (m_revealed[u"kind"_s] == "flatpak"_L1)
        flatpak({u"override"_s, u"--user"_s, u"--reset"_s, id});
}

void Access::flatpak(const QStringList &a)
{
    const QString id = m_revealed[u"id"_s].toString();
    auto *p = new QProcess(this);
    const auto end = [this, p, id](bool ok) {
        p->deleteLater();
        if (m_revealed[u"id"_s] != id)
            return;
        m_error = ok ? QString() : tr("The change wasn't saved. Try it again.");
        restore();
    };
    connect(p, &QProcess::finished, this, [end](int code, QProcess::ExitStatus how) { end(how == QProcess::NormalExit && code == 0); });
    connect(p, &QProcess::errorOccurred, this, [end](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) end(false); });
    p->start(u"flatpak"_s, a);
}
