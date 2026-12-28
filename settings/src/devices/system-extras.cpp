// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "system-extras.h"
#include <KConfigGroup>
#include <KSharedConfig>
#include <QDBusObjectPath>
#include <QProcess>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

SystemExtras::SystemExtras(QObject *parent)
    : QObject(parent)
    , m_hasSamba(!QStandardPaths::findExecutable(u"net"_s).isEmpty())
    , m_hasRemoteDesktop(!QStandardPaths::findExecutable(u"krdpserver"_s).isEmpty())
{
    m_remoteDesktop = KSharedConfig::openConfig(u"krdprc"_s, KConfig::NoGlobals)->group(u"General"_s).readEntry("Autostart", false);
    if (m_hasSamba)
        loadShares();
    loadThunderbolt();
    Bus::call(this, {u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s},
              u"CanRebootToFirmwareSetup"_s, {}, [this](const QDBusMessage &o) {
        if (!Bus::failed(o))
            m_canRebootFirmware = o.arguments().value(0).toString() == u"yes"_s;
        Q_EMIT changed();
    });
}

void SystemExtras::loadShares()
{
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p](int code, QProcess::ExitStatus) {
        m_shares.clear();
        if (code == 0) {
            QString curName, curPath;
            const QString out = QString::fromUtf8(p->readAllStandardOutput());
            for (const QString &line : out.split(u'\n')) {
                const QString t = line.trimmed();
                if (t.startsWith(u'[') && t.endsWith(u']')) {
                    if (!curName.isEmpty())
                        m_shares << QVariantMap{{u"name"_s, curName}, {u"path"_s, curPath}};
                    curName = t.mid(1, t.size() - 2);
                    curPath.clear();
                } else if (t.startsWith("path="_L1)) {
                    curPath = t.mid(5);
                }
            }
            if (!curName.isEmpty())
                m_shares << QVariantMap{{u"name"_s, curName}, {u"path"_s, curPath}};
        }
        p->deleteLater();
        Q_EMIT changed();
    });
    p->start(u"net"_s, {u"usershare"_s, u"info"_s, u"--long"_s});
}

void SystemExtras::addShare(const QString &name, const QString &path, bool writable)
{
    if (!m_hasSamba || name.trimmed().isEmpty() || path.trimmed().isEmpty())
        return;
    m_error.clear();
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p](int code, QProcess::ExitStatus) {
        if (code != 0)
            m_error = tr("Couldn't share the folder.") + u' ' + QString::fromUtf8(p->readAllStandardError()).trimmed();
        p->deleteLater();
        loadShares();
    });
    p->start(u"net"_s, {u"usershare"_s, u"add"_s, name.trimmed(), path.trimmed(), QString(), writable ? u"Everyone:F"_s : u"Everyone:R"_s, u"guest_ok=y"_s});
}

void SystemExtras::removeShare(const QString &name)
{
    if (!m_hasSamba || name.isEmpty())
        return;
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p] { p->deleteLater(); loadShares(); });
    p->start(u"net"_s, {u"usershare"_s, u"delete"_s, name});
}

void SystemExtras::setRemoteDesktop(bool yes)
{
    auto cfg = KSharedConfig::openConfig(u"krdprc"_s, KConfig::NoGlobals);
    cfg->group(u"General"_s).writeEntry("Autostart", yes);
    cfg->sync();
    m_remoteDesktop = yes;
    QProcess::startDetached(u"systemctl"_s, {u"--user"_s, yes ? u"enable"_s : u"disable"_s, u"--now"_s, u"app-org.kde.krdpserver.service"_s});
    Q_EMIT changed();
}

void SystemExtras::loadThunderbolt()
{
    Bus::call(this, {u"org.freedesktop.bolt"_s, u"/org/freedesktop/bolt"_s, u"org.freedesktop.bolt1.Manager"_s}, u"ListDevices"_s, {}, [this](const QDBusMessage &o) {
        m_thunderbolt.clear();
        if (!Bus::failed(o)) {
            for (const auto &path : qdbus_cast<QList<QDBusObjectPath>>(o.arguments().value(0))) {
                Bus::read(this, {u"org.freedesktop.bolt"_s, path.path(), u"org.freedesktop.bolt1.Device"_s}, [this](const QVariantMap &v, bool ok) {
                    if (ok && v[u"Type"_s].toUInt() != 1) { // skip host controller
                        m_thunderbolt << QVariantMap{{u"uid"_s, v[u"Uid"_s].toString()}, {u"name"_s, v[u"Name"_s].toString()}, {u"status"_s, v[u"Status"_s].toString()}};
                        Q_EMIT changed();
                    }
                });
            }
        }
        Q_EMIT changed();
    });
}

void SystemExtras::authorizeThunderbolt(const QString &uid)
{
    Bus::call(this, {u"org.freedesktop.bolt"_s, u"/org/freedesktop/bolt"_s, u"org.freedesktop.bolt1.Manager"_s},
              u"EnrollDevice"_s, {uid, u"auto"_s, u"none"_s}, [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            m_error = tr("Couldn't authorize the Thunderbolt device.") + u' ' + Bus::proc(o);
        loadThunderbolt();
    });
}

void SystemExtras::rebootToFirmware()
{
    Bus::call(this, {u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s},
              u"SetRebootToFirmwareSetup"_s, {true}, [this](const QDBusMessage &o) {
        if (Bus::failed(o)) {
            m_error = tr("Couldn't schedule firmware setup on next restart.") + u' ' + Bus::proc(o);
            Q_EMIT changed();
            return;
        }
        Bus::call(this, {u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s}, u"Reboot"_s, {true}, {});
    });
}
