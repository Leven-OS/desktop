// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "profile.h"
#include "addresses.h"
#include <QCoreApplication>
#include <chrono>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

static const QString General = u"connection"_s, Ip4 = u"ipv4"_s, Security = u"802-11-wireless-security"_s;
// Seconds to confirm that the internet works with the new address
static constexpr int ConfirmTime = 20;

static const QString InterfaceIp4 = u"org.freedesktop.NetworkManager.IP4Config"_s, InterfaceIp6 = u"org.freedesktop.NetworkManager.IP6Config"_s;

Profile::Profile(QObject *parent) : QObject(parent), m_network(Sit::shared())
{
    connect(m_network, &Sit::changed, this, &Profile::build);
    connect(m_network, &Sit::connection, this, [this](const QString &is_active, uint status, uint) {
        if (m_tracked.isEmpty() || is_active != m_tracked)
            return;
        if (status == Sit::TurnedOn && m_attempt == u"isTrying"_s) {
            m_tracked.clear();
            setAttempt(u"waiting"_s, ConfirmTime);
            m_countdown.start(1s);
        } else if (status == Sit::TurnedOff && m_attempt == u"isTrying"_s) {
            setError(tr("The network doesn't work with this address, so the previous settings are back."));
            undo();
        } else if (status == Sit::TurnedOn || status == Sit::TurnedOff) {
            m_tracked.clear();
            setAttempt(u"nothing"_s);
        }
    });
    connect(&m_countdown, &QTimer::timeout, this, [this] {
        if (m_remaining > 1)
            return setAttempt(m_attempt, m_remaining - 1);
        setError(tr("The new address wasn't confirmed, so the previous settings are back."));
        undo();
    });
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        if (m_attempt != u"isTrying"_s && m_attempt != u"waiting"_s)
            return;
        auto m = QDBusMessage::createMethodCall(Sit::Service, m_historyPos, Sit::SavedLook, u"Update"_s);
        m << QVariant::fromValue(m_original);
        QDBusConnection::systemBus().call(m, QDBus::Block, 2000);
        m = QDBusMessage::createMethodCall(Sit::Service, Sit::PathBar, Sit::Service, u"ActivateConnection"_s);
        const auto nothing = QVariant::fromValue(QDBusObjectPath(u"/"_s));
        m << QVariant::fromValue(QDBusObjectPath(m_historyPos)) << nothing << nothing;
        QDBusConnection::systemBus().call(m, QDBus::Block, 2000);
    });
}

Profile::~Profile() = default;

void Profile::setPath(const QString &path)
{
    if (path == m_path)
        return;
    if (m_attempt == u"isTrying"_s || m_attempt == u"waiting"_s)
        undo();
    m_path = path;
    setError({});
    hidePassword();
    build();
}

void Profile::build()
{
    const Partitions p = m_network->profiles().value(m_path);
    if (p.isEmpty()) {
        m_details.clear();
        Q_EMIT changed();
        return;
    }
    const auto general = p[General], ip = p[Ip4];
    const auto addresses = qdbus_cast<QList<QVariantMap>>(ip[u"address-data"_s]);
    const QString is_active = m_network->is_active(m_path);
    const Tree &s = m_network->tree();
    const auto devices = qdbus_cast<QList<QDBusObjectPath>>(s.value(is_active, Sit::IsActive, u"Devices"_s)).value(0).path();
    const auto first = [&](const QString &object, const QString &iface) { return qdbus_cast<QList<QVariantMap>>(s.value(object, iface, u"AddressData"_s)).value(0); };
    const QString ip4 = s.link(is_active, Sit::IsActive, u"Ip4Config"_s), ip6 = s.link(is_active, Sit::IsActive, u"Ip6Config"_s);
    QStringList dns;
    for (const auto &d : qdbus_cast<QList<QVariantMap>>(s.value(ip4, InterfaceIp4, u"NameserverData"_s)))
        dns << d[u"address"_s].toString();
    const auto ted = first(ip4, InterfaceIp4);
    // 0 = undecided, then the service's guess applies (3 = probably yes, e.g. a phone)
    const int metered = general[u"metered"_s].toInt();
    m_details = {
        {u"label"_s, general[u"id"_s]},
        {u"kind"_s, general[u"type"_s]},
        {u"attached"_s, !is_active.isEmpty() && m_network->status(is_active) == Sit::TurnedOn},
        {u"automatic"_s, general.value(u"autoconnect"_s, true)},
        {u"metered"_s, metered == 1 || (metered == 0 && s.value(devices, Sit::Devices, u"Metered"_s).toUInt() == 3)},
        {u"manual"_s, ip[u"method"_s] == u"manual"_s},
        {u"address"_s, addresses.value(0)[u"address"_s].toString()},
        {u"mask"_s, addresses.isEmpty() ? QString() : Addresses::mask(addresses.first()[u"prefix"_s].toInt())},
        {u"gateway"_s, ip[u"gateway"_s].toString()},
        {u"dns"_s, ip[u"dns-data"_s].toStringList().join(u", "_s)},
        {u"currentAddress"_s, ted[u"address"_s].toString()},
        {u"currentMask"_s, ted.isEmpty() ? QString() : Addresses::mask(ted[u"prefix"_s].toInt())},
        {u"currentGateway"_s, s.value(ip4, InterfaceIp4, u"Gateway"_s).toString()},
        {u"currentDns"_s, dns.join(u", "_s)},
        {u"currentAddress6"_s, first(ip6, InterfaceIp6)[u"address"_s].toString()},
        {u"mac"_s, s.value(devices, Sit::Devices, u"HwAddress"_s).toString()},
        {u"hasPassword"_s, QStringList{u"wpa-psk"_s, u"sae"_s}.contains(p[Security][u"key-mgmt"_s].toString())},
    };
    Q_EMIT changed();
}

QVariantMap Profile::checkNow(const QVariantMap &a)
{
    QVariantMap ch;
    const auto write = [&](const QString &pole, const QString &text) { if (!text.isEmpty()) ch[pole] = text; };
    const QString address = a[u"address"_s].toString().trimmed(), gateway = a[u"gateway"_s].toString().trimmed();
    const int len = Addresses::maskLength(a[u"mask"_s].toString().trimmed());
    if (a[u"manual"_s].toBool()) {
        if (!Addresses::isValid4(address))
            write(u"address"_s, tr("Four numbers from 0 to 255 separated by dots, for example 192.168.1.20."));
        if (len < 1 || len > 32)
            write(u"mask"_s, tr("For example 255.255.255.0."));
        if (ch.isEmpty() && !Addresses::usable(address, len))
            write(u"address"_s, tr("This address belongs to the network itself, a device can't use it."));
        if (!gateway.isEmpty() && !Addresses::isValid4(gateway))
            write(u"gateway"_s, tr("Four numbers from 0 to 255 separated by dots."));
        else if (!gateway.isEmpty() && gateway == address)
            write(u"gateway"_s, tr("The router needs a different address than this computer."));
        else if (!gateway.isEmpty() && ch.isEmpty() && !Addresses::inSameNetwork(address, gateway, len))
            write(u"gateway"_s, tr("The router isn't in the same network as the address."));
    }
    for (const auto &d : Addresses::list(a[u"dns"_s].toString()))
        if (!Addresses::isValid4(d))
            write(u"dns"_s, tr("“%1” isn't an address.").arg(d));
    return ch;
}

void Profile::use_it(const QVariantMap &a)
{
    if (m_attempt != u"nothing"_s || !checkNow(a).isEmpty())
        return;
    setError({});
    m_historyPos = m_path;
    m_original = m_network->profiles().value(m_historyPos);
    Partitions newer = m_original;
    auto &ip = newer[Ip4];
    // Legacy entries take precedence in the service and would override new values
    for (const auto &old : {u"addresses"_s, u"dns"_s, u"address-data"_s, u"gateway"_s, u"dns-data"_s})
        ip.remove(old);
    const bool manual = a[u"manual"_s].toBool();
    ip[u"method"_s] = manual ? u"manual"_s : u"auto"_s;
    if (manual) {
        ip[u"address-data"_s] = QVariant::fromValue(QList<QVariantMap>{{{u"address"_s, a[u"address"_s].toString().trimmed()}, {u"prefix"_s, uint(Addresses::maskLength(a[u"mask"_s].toString().trimmed()))}}});
        if (const QString b = a[u"gateway"_s].toString().trimmed(); !b.isEmpty())
            ip[u"gateway"_s] = b;
    }
    const auto dns = Addresses::list(a[u"dns"_s].toString());
    if (!dns.isEmpty())
        ip[u"dns-data"_s] = dns;
    ip[u"ignore-auto-dns"_s] = !dns.isEmpty();
    m_network->modify(this, m_historyPos, newer, [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            return setError(tr("The address couldn't be saved.") + u' ' + Bus::proc(o));
        if (!m_network->is_active(m_historyPos).isEmpty())
            turnOnAgain(true);
    });
}

void Profile::turnOnAgain(bool trial)
{
    setAttempt(trial ? u"isTrying"_s : u"reverting"_s);
    m_network->turn_on(this, m_historyPos, {}, {}, [this, trial](const QDBusMessage &o) {
        if (!Bus::failed(o)) {
            m_tracked = o.arguments().value(0).value<QDBusObjectPath>().path();
            if (m_network->status(m_tracked) == Sit::TurnedOn)
                Q_EMIT m_network->connection(m_tracked, Sit::TurnedOn, 0);
            return;
        }
        if (trial) {
            setError(tr("The network doesn't work with this address, so the previous settings are back."));
            return undo();
        }
        setAttempt(u"nothing"_s);
    });
}

void Profile::keep()
{
    if (m_attempt != u"waiting"_s)
        return;
    m_countdown.stop();
    m_original.clear();
    setAttempt(u"nothing"_s);
}

void Profile::undo()
{
    m_countdown.stop();
    m_tracked.clear();
    if (m_original.isEmpty())
        return setAttempt(u"nothing"_s);
    setAttempt(u"reverting"_s);
    m_network->modify(this, m_historyPos, m_original, [this](const QDBusMessage &o) {
        if (Bus::failed(o)) {
            setAttempt(u"nothing"_s);
            return setError(tr("The previous settings couldn't be restored.") + u' ' + Bus::proc(o));
        }
        m_original.clear();
        turnOnAgain(false);
    });
}

void Profile::showPassword()
{
    const QString path = m_path;
    Bus::call(this, {Sit::Service, path, Sit::SavedLook}, u"GetSecrets"_s, {Security}, [this, path](const QDBusMessage &o) {
        if (path != m_path)
            return;
        const auto secrets = Bus::failed(o) ? Partitions() : qdbus_cast<Partitions>(o.arguments().value(0));
        m_password = secrets[Security][u"psk"_s].toString();
        if (m_password.isEmpty())
            return setError(tr("The password couldn't be read."));
        Q_EMIT passwordChanged();
    });
}

void Profile::hidePassword()
{
    m_password.clear();
    Q_EMIT passwordChanged();
}

void Profile::modify(const Partitions &newer, const QString &error)
{
    setError({});
    m_network->modify(this, m_path, newer, [this, error](const QDBusMessage &o) {
        if (Bus::failed(o))
            setError(error + u' ' + Bus::proc(o));
        Q_EMIT changed();
    });
}

void Profile::setMetered(bool yes)
{
    Partitions newer = m_network->profiles().value(m_path);
    // NMMetered: 1 yes, 2 no
    newer[General][u"metered"_s] = yes ? 1 : 2;
    modify(newer, tr("The change couldn't be saved."));
}

void Profile::setAutomatic(bool yes)
{
    Partitions newer = m_network->profiles().value(m_path);
    newer[General][u"autoconnect"_s] = yes;
    modify(newer, tr("The change couldn't be saved."));
}

void Profile::setAttempt(const QString &attempt, int remaining)
{
    m_attempt = attempt;
    m_remaining = remaining;
    Q_EMIT attemptChanged();
}

void Profile::setError(const QString &text)
{
    if (text == m_error)
        return;
    m_error = text;
    Q_EMIT errorChanged();
}
