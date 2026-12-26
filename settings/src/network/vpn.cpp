// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "vpn.h"
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <memory>

using namespace Qt::StringLiterals;

static const QString General = u"connection"_s;

Vpn::Vpn(QObject *parent) : QObject(parent), m_network(Sit::shared())
{
    connect(m_network, &Sit::changed, this, &Vpn::build);
    connect(m_network, &Sit::connection, this, [this](const QString &is_active, uint status, uint reason) {
        if (m_tracked.isEmpty() || is_active != m_tracked || (status != Sit::TurnedOn && status != Sit::TurnedOff))
            return;
        m_tracked.clear();
        // 2 = turned off by the user
        if (status == Sit::TurnedOff && reason != 2)
            setError(reason == 9 || reason == 10 ? tr("%1 refused the sign-in.").arg(m_trackedName) : tr("%1 couldn't be connected. Its server doesn't respond.").arg(m_trackedName));
    });
    build();
}

void Vpn::build()
{
    m_list.clear();
    const auto &profiles = m_network->profiles();
    for (auto p = profiles.cbegin(); p != profiles.cend(); ++p) {
        const auto general = p->value(General);
        const QString kind = general[u"type"_s].toString();
        if (kind != u"vpn"_s && kind != u"wireguard"_s)
            continue;
        const QString is_active = m_network->is_active(p.key());
        // org.freedesktop.NetworkManager.openvpn -> openvpn
        const QString service = p->value(u"vpn"_s)[u"service-type"_s].toString().section(u'.', -1);
        m_list << QVariantMap{{u"profile"_s, p.key()}, {u"label"_s, general[u"id"_s]},
                                {u"kind"_s, kind == u"wireguard"_s ? u"WireGuard"_s : service == u"openvpn"_s ? u"OpenVPN"_s : service},
                                {u"status"_s, is_active.isEmpty() ? u"turnedOff"_s : m_network->status(is_active) == Sit::TurnedOn ? u"isOn"_s : u"connecting"_s}};
    }
    Q_EMIT changed();
}

bool Vpn::canAdd() const { return !QStandardPaths::findExecutable(u"nmcli"_s).isEmpty(); }

void Vpn::toggle(const QString &profile, bool yes)
{
    setError({});
    m_trackedName = m_network->profiles().value(profile).value(General)[u"id"_s].toString();
    if (!yes) {
        m_tracked.clear();
        return m_network->turnOff(this, m_network->is_active(profile), [this](const QDBusMessage &o) {
            if (Bus::failed(o))
                setError(tr("%1 couldn't be turned off.").arg(m_trackedName) + u' ' + Bus::proc(o));
        });
    }
    m_network->turn_on(this, profile, {}, {}, [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            setError(tr("%1 couldn't be turned on.").arg(m_trackedName) + u' ' + Bus::proc(o));
        else
            m_tracked = o.arguments().value(0).value<QDBusObjectPath>().path();
        Q_EMIT changed();
    });
}

void Vpn::add(const QUrl &file)
{
    setError({});
    const QFileInfo f(file.toLocalFile());
    // WireGuard takes the interface name from the file name, max 15 plain chars, so use a copy
    static const QRegularExpression unsuitable(u"[^A-Za-z0-9_=+.-]"_s);
    QString name = f.completeBaseName().replace(unsuitable, u"-"_s).left(15);
    if (name.isEmpty() || name == u"."_s)
        name = u"vpn"_s;
    const bool openvpn = f.suffix().toLower() == u"ovpn"_s;
    auto folder = std::make_shared<QTemporaryDir>();
    const QString duplicate = folder->filePath(name + (openvpn ? u".ovpn"_s : u".conf"_s));
    // OpenVPN may reference keys next to it, a copy would break that
    if (!openvpn && !QFile::copy(f.filePath(), duplicate))
        return setError(tr("The file can't be read."));
    m_adding = true;
    Q_EMIT changed();
    auto *p = new QProcess(this);
    p->setProcessChannelMode(QProcess::MergedChannels);
    const auto done = [this, p, folder, openvpn](bool success) {
        const QString listing = QString::fromUtf8(p->readAll());
        p->deleteLater();
        m_adding = false;
        if (!success)
            // With a missing plugin nmcli says: failed to load VPN plugin
            setError(openvpn && listing.contains("plugin"_L1) ? tr("Support for OpenVPN isn't installed. Install the package network-manager-openvpn.")
                                                               : tr("The file isn't a valid VPN configuration."));
        Q_EMIT changed();
    };
    connect(p, &QProcess::finished, this, [done](int code, QProcess::ExitStatus status) { done(status == QProcess::NormalExit && code == 0); });
    connect(p, &QProcess::errorOccurred, this, [done](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) done(false); });
    p->start(u"nmcli"_s, {u"connection"_s, u"import"_s, u"type"_s, openvpn ? u"openvpn"_s : u"wireguard"_s, u"file"_s, openvpn ? f.filePath() : duplicate});
}

void Vpn::remove(const QString &profile)
{
    setError({});
    m_network->erase(this, profile, [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            setError(tr("The VPN couldn't be removed.") + u' ' + Bus::proc(o));
    });
}

void Vpn::setError(const QString &text)
{
    if (text == m_error)
        return;
    m_error = text;
    Q_EMIT errorChanged();
}
