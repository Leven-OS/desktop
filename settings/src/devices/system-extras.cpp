// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "system-extras.h"
#include <KUser>
#include <QDBusObjectPath>
#include <QDir>
#include <QFile>
#include <QHostInfo>
#include <QProcess>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

static const QString Login = u"org.freedesktop.login1"_s, LoginPath = u"/org/freedesktop/login1"_s, LoginManager = u"org.freedesktop.login1.Manager"_s;
static const QString Bolt = u"org.freedesktop.bolt"_s, BoltPath = u"/org/freedesktop/bolt"_s, BoltManager = u"org.freedesktop.bolt1.Manager"_s;
static const QString Helper = QStringLiteral(SHARING_HELPER);

// Shares are read straight from the helper's files, which everyone may read
static QString shareFolder() { return qEnvironmentVariable("LEVEN_SHARES", u"/etc/samba/leven.d"_s); }

SystemExtras::SystemExtras(QObject *parent)
    : QObject(parent)
    , m_address(u"\\\\"_s + QHostInfo::localHostName())
    , m_user(KUser().loginName())
    , m_hasSharing(!QStandardPaths::findExecutable(u"smbpasswd"_s, {u"/usr/bin"_s, u"/usr/sbin"_s}).isEmpty() && QFile::exists(Helper))
{
    if (m_hasSharing)
        loadShares();
    loadThunderbolt();
    Bus::call(this, {Login, LoginPath, LoginManager}, u"CanRebootToFirmwareSetup"_s, {}, [this](const QDBusMessage &o) {
        const QString answer = Bus::failed(o) ? QString() : o.arguments().value(0).toString();
        m_canRebootFirmware = answer == u"yes"_s || answer == u"challenge"_s;
        Q_EMIT changed();
    });
}

void SystemExtras::loadShares()
{
    m_shares.clear();
    const QDir folder(shareFolder());
    for (const QString &file : folder.entryList({u"*.conf"_s}, QDir::Files, QDir::Name)) {
        QString name, path, user;
        QFile f(folder.filePath(file));
        if (!f.open(QIODevice::ReadOnly))
            continue;
        for (const QString &line : QString::fromUtf8(f.readAll()).split(u'\n')) {
            const QString t = line.trimmed();
            if (t.startsWith(u'[') && t.endsWith(u']'))
                name = t.mid(1, t.size() - 2);
            else if (t.startsWith("path = "_L1))
                path = t.mid(7);
            else if (t.startsWith("valid users = "_L1))
                user = t.mid(14);
        }
        if (user == m_user)
            m_shares << QVariantMap{{u"name"_s, name}, {u"path"_s, path}};
    }
    Q_EMIT changed();
}

void SystemExtras::administer(const QStringList &arguments, const QByteArray &input)
{
    if (!m_hasSharing || m_sharingBusy)
        return;
    m_error.clear();
    m_sharingBusy = true;
    Q_EMIT changed();
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p](int code, QProcess::ExitStatus) {
        // 126 is a closed password window, that is not an error
        if (code != 0 && code != 126)
            m_error = tr("The sharing couldn't be changed.") + u' ' + QString::fromUtf8(p->readAllStandardError()).trimmed();
        m_sharingBusy = false;
        p->deleteLater();
        loadShares();
    });
    p->start(u"pkexec"_s, QStringList{Helper} + arguments);
    p->write(input);
    p->closeWriteChannel();
}

void SystemExtras::addShare(const QUrl &folder, const QString &password, bool writable)
{
    if (folder.isLocalFile() && !password.isEmpty())
        administer({u"share"_s, folder.toLocalFile(), writable ? u"rw"_s : u"ro"_s}, password.toUtf8() + '\n');
}

void SystemExtras::removeShare(const QString &name)
{
    administer({u"unshare"_s, name}, {});
}

void SystemExtras::loadThunderbolt()
{
    Bus::call(this, {Bolt, BoltPath, BoltManager}, u"ListDevices"_s, {}, [this](const QDBusMessage &o) {
        m_thunderbolt.clear();
        Q_EMIT changed();
        if (Bus::failed(o))
            return;
        for (const auto &path : qdbus_cast<QList<QDBusObjectPath>>(o.arguments().value(0))) {
            Bus::read(this, {Bolt, path.path(), u"org.freedesktop.bolt1.Device"_s}, [this](const QVariantMap &v, bool ok) {
                // The computer's own controller is listed too
                if (ok && v[u"Type"_s].toString() != u"host"_s) {
                    m_thunderbolt << QVariantMap{{u"uid"_s, v[u"Uid"_s].toString()}, {u"name"_s, v[u"Name"_s].toString()}, {u"status"_s, v[u"Status"_s].toString()}};
                    Q_EMIT changed();
                }
            });
        }
    });
}

void SystemExtras::authorizeThunderbolt(const QString &uid)
{
    Bus::call(this, {Bolt, BoltPath, BoltManager}, u"EnrollDevice"_s, {uid, u"auto"_s, u"none"_s}, [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            m_error = tr("Couldn't allow the Thunderbolt device.") + u' ' + Bus::proc(o);
        loadThunderbolt();
    });
}

void SystemExtras::rebootToFirmware()
{
    Bus::call(this, {Login, LoginPath, LoginManager}, u"SetRebootToFirmwareSetup"_s, {true}, [this](const QDBusMessage &o) {
        if (Bus::failed(o)) {
            m_error = tr("Couldn't restart into firmware setup.") + u' ' + Bus::proc(o);
            Q_EMIT changed();
            return;
        }
        Bus::call(this, {Login, LoginPath, LoginManager}, u"Reboot"_s, {true}, {});
    });
}
