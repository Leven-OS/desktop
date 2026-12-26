// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "proxy.h"
#include "addresses.h"
#include <KConfigGroup>
#include <KSharedConfig>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

using namespace Qt::StringLiterals;

// kioslaverc numbers: 0 none, 1 manual, 2 script (3 and 4 are not offered)
enum { NoneX = 0, Manual = 1, Script = 2 };

static KConfigGroup group() { return KSharedConfig::openConfig(u"kioslaverc"_s, KConfig::NoGlobals)->group(u"Proxy Settings"_s); }

Proxy::Proxy(QObject *parent) : QObject(parent) { load(); }

void Proxy::load()
{
    const auto g = group();
    const int typ = g.readEntry("ProxyType", 0);
    m_kind = typ == Manual ? u"manual"_s : typ == Script ? u"script"_s : u"none"_s;
    // Format is "http://address port", older settings use a colon
    const QUrl u(g.readEntry("httpProxy").replace(u' ', u':'));
    m_details = {{u"address"_s, u.host()}, {u"port"_s, u.port() > 0 ? QString::number(u.port()) : QString()},
               {u"exceptions"_s, g.readEntry("NoProxyFor").split(u',', Qt::SkipEmptyParts).join(u", "_s)}, {u"script"_s, g.readEntry("Proxy Config Script")}};
    Q_EMIT changed();
}

QVariantMap Proxy::checkNow(const QString &kind, const QVariantMap &u)
{
    QVariantMap ch;
    if (kind == u"manual"_s) {
        static const QRegularExpression name(u"^[A-Za-z0-9]([A-Za-z0-9.-]*[A-Za-z0-9])?$"_s);
        const QString address = u[u"address"_s].toString().trimmed();
        static const QRegularExpression numbersShown(u"^[0-9.]+$"_s);
        if (!name.match(address).hasMatch() || (numbersShown.match(address).hasMatch() && !Addresses::isValid4(address)))
            ch[u"address"_s] = tr("A name or an address without http://, for example proxy.company.com.");
        bool ok = false;
        const int port = u[u"port"_s].toString().trimmed().toInt(&ok);
        if (!ok || port < 1 || port > 65535)
            ch[u"port"_s] = tr("A number from 1 to 65535.");
        static const QRegularExpression exception(u"^[A-Za-z0-9.*:/_-]+$"_s);
        for (const auto &v : Addresses::list(u[u"exceptions"_s].toString()))
            if (!exception.match(v).hasMatch())
                ch[u"exceptions"_s] = tr("“%1” isn't an address.").arg(v);
    } else if (kind == u"script"_s) {
        const QUrl s(u[u"script"_s].toString().trimmed(), QUrl::StrictMode);
        if (!s.isValid() || !(s.isLocalFile() || ((s.scheme() == u"http"_s || s.scheme() == u"https"_s) && !s.host().isEmpty())))
            ch[u"script"_s] = tr("A web address starting with http:// or https://.");
    }
    return ch;
}

void Proxy::save(const QString &kind, const QVariantMap &u)
{
    if (!checkNow(kind, u).isEmpty())
        return;
    auto g = group();
    g.writeEntry("ProxyType", int(kind == u"manual"_s ? Manual : kind == u"script"_s ? Script : NoneX));
    if (kind == u"manual"_s) {
        const QString goal = u"http://%1 %2"_s.arg(u[u"address"_s].toString().trimmed(), u[u"port"_s].toString().trimmed());
        for (const char *key : {"httpProxy", "httpsProxy", "ftpProxy"})
            g.writeEntry(key, goal);
        g.writeEntry("NoProxyFor", Addresses::list(u[u"exceptions"_s].toString()).join(u','));
        g.writeEntry("ReversedException", false);
    } else if (kind == u"script"_s) {
        g.writeEntry("Proxy Config Script", u[u"script"_s].toString().trimmed());
    }
    const bool success = g.sync();
    auto m = QDBusMessage::createSignal(u"/KIO/Scheduler"_s, u"org.kde.KIO.Scheduler"_s, u"reparseSlaveConfiguration"_s);
    m << QString();
    QDBusConnection::sessionBus().send(m);
    load();
    m_error = success && writeVariables() ? QString() : tr("The settings couldn't be saved to the disk.");
    Q_EMIT changed();
}

QString Proxy::variablesFile() { return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/environment.d/60-proxy.conf"_s; }

bool Proxy::writeVariables() const
{
    const QString file = variablesFile();
    // A script cannot be expressed in environment variables
    if (m_kind != u"manual"_s)
        return !QFile::exists(file) || QFile::remove(file);
    QDir().mkpath(QFileInfo(file).path());
    QSaveFile f(file);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    const QString goal = u"http://%1:%2/"_s.arg(m_details[u"address"_s].toString(), m_details[u"port"_s].toString());
    const QString exceptions = (Addresses::list(m_details[u"exceptions"_s].toString()) << u"localhost"_s << u"127.0.0.1"_s).join(u',');
    // Some programs read only lowercase names, others only uppercase
    for (const auto &j : {u"http_proxy"_s, u"https_proxy"_s, u"ftp_proxy"_s})
        f.write(u"%1=%3\n%2=%3\n"_s.arg(j, j.toUpper(), goal).toUtf8());
    f.write(u"no_proxy=%1\nNO_PROXY=%1\n"_s.arg(exceptions).toUtf8());
    return f.commit();
}
