// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "internet.h"
#include <algorithm>

using namespace Qt::StringLiterals;

// NM80211ApSecurityFlags
enum { KeyPassword = 0x100, KeyEnterprise = 0x200, KeySae = 0x400, KeyOwe = 0x800, KeyEnterprise192 = 0x2000 };

static const QString Security = u"802-11-wireless-security"_s, Radio = u"802-11-wireless"_s, Connection_ = u"connection"_s;

static QString accessPointProtection(const Tree &s, const QString &v)
{
    const uint keyHandler = s.value(v, Sit::AccessPoint, u"WpaFlags"_s).toUInt() | s.value(v, Sit::AccessPoint, u"RsnFlags"_s).toUInt();
    if (keyHandler & KeyPassword)
        return u"secret"_s;
    if (keyHandler & KeySae)
        return u"sae"_s;
    if (keyHandler & (KeyEnterprise | KeyEnterprise192))
        return u"company"_s;
    if (keyHandler & KeyOwe)
        return u"owe"_s;
    // Privacy without WPA = broken WEP
    return s.value(v, Sit::AccessPoint, u"Flags"_s).toUInt() & 1 ? u"former"_s : u"none"_s;
}

static QString networkName(const QByteArray &ssid) { return QString::fromUtf8(ssid); }

Internet::Internet(QObject *parent) : QObject(parent), m_network(Sit::shared())
{
    connect(m_network, &Sit::changed, this, &Internet::build);
    connect(m_network, &Sit::connection, this, &Internet::turnedOut);
    build();
}

void Internet::build()
{
    m_networks = buildNetworks();
    m_cables = buildCables();
    m_hotspotActive = false;
    m_hotspotProfile.clear();
    const auto &profiles = m_network->profiles();
    for (auto p = profiles.cbegin(); p != profiles.cend(); ++p) {
        if (p->value(Connection_).value(u"type"_s) == Radio && p->value(Radio).value(u"mode"_s) == u"ap"_s) {
            const QString active = m_network->is_active(p.key());
            if (!active.isEmpty() && m_network->status(active) == Sit::TurnedOn) {
                m_hotspotActive = true;
                m_hotspotProfile = p.key();
                m_hotspotName = networkName(p->value(Radio).value(u"ssid"_s).toByteArray());
                break;
            }
        }
    }
    Q_EMIT changed();
}

QVariantList Internet::buildNetworks() const
{
    const Tree &s = m_network->tree();
    if (!wifi())
        return {};
    QMap<QString, QVariantMap> byName;
    for (const auto &v : s.paths(Sit::AccessPoint)) {
        const QString label = networkName(s.value(v, Sit::AccessPoint, u"Ssid"_s).toByteArray());
        const int strength = s.value(v, Sit::AccessPoint, u"Strength"_s).toUInt();
        if (label.isEmpty() || (byName.contains(label) && byName[label][u"strength"_s].toInt() >= strength))
            continue;
        byName[label] = {{u"label"_s, label}, {u"strength"_s, strength}, {u"protection"_s, accessPointProtection(s, v)}, {u"accessPoint"_s, v}, {u"status"_s, u"nothing"_s}, {u"profile"_s, QString()}};
    }
    const auto &profiles = m_network->profiles();
    for (auto p = profiles.cbegin(); p != profiles.cend(); ++p) {
        if (p->value(Connection_).value(u"type"_s) != Radio)
            continue;
        const QString label = networkName(p->value(Radio).value(u"ssid"_s).toByteArray());
        const QString is_active = m_network->is_active(p.key());
        if (!byName.contains(label) && is_active.isEmpty())
            continue;
        auto &r = byName[label];
        if (r.isEmpty())
            r = {{u"label"_s, label}, {u"strength"_s, 0}, {u"protection"_s, p->contains(Security) ? u"secret"_s : u"none"_s}};
        if (r.value(u"status"_s) == u"attached"_s)
            continue;
        r[u"profile"_s] = p.key();
        r[u"status"_s] = is_active.isEmpty() ? u"savedLook"_s : m_network->status(is_active) == Sit::TurnedOn ? u"attached"_s : u"connecting"_s;
    }
    QVariantList everything;
    for (const auto &r : std::as_const(byName))
        everything << r;
    const auto order = [](const QVariantMap &r) {
        const QString st = r[u"status"_s].toString();
        return (st == u"attached"_s ? 0 : st == u"connecting"_s ? 1 : st == u"savedLook"_s ? 2 : 3) * 10 - r[u"strength"_s].toInt() / 25;
    };
    std::stable_sort(everything.begin(), everything.end(), [&](const QVariant &a, const QVariant &b) { return order(a.toMap()) < order(b.toMap()); });
    return everything;
}

QVariantList Internet::buildCables() const
{
    const Tree &s = m_network->tree();
    QVariantList everything;
    for (const auto &z : m_network->devices(Sit::Cable)) {
        const uint status = s.value(z, Sit::Devices, u"State"_s).toUInt();
        const QString is_active = s.link(z, Sit::Devices, u"ActiveConnection"_s);
        QString profile = s.link(is_active, Sit::IsActive, u"Connection"_s);
        // An unplugged cable shows the profile that would activate on it
        if (profile.isEmpty())
            for (const auto &c : qdbus_cast<QList<QDBusObjectPath>>(s.value(z, Sit::Devices, u"AvailableConnections"_s)))
                profile = c.path();
        everything << QVariantMap{{u"devices"_s, z}, {u"label"_s, s.value(z, Sit::Devices, u"Interface"_s)}, {u"profile"_s, profile},
                           {u"status"_s, status >= 100 && status < 110 ? u"attached"_s : status <= 20 ? u"disconnected"_s : status == 30 || status >= 110 ? u"switchedOff"_s : u"connecting"_s}};
    }
    return everything;
}

void Internet::toggleWifi(bool yes)
{
    setError({});
    Bus::call(this, {Sit::Service, Sit::PathBar, u"org.freedesktop.DBus.Properties"_s}, u"Set"_s,
                      {Sit::Service, u"WirelessEnabled"_s, QVariant::fromValue(QDBusVariant(yes))}, [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            setError(tr("Wi-Fi couldn't be switched.") + u' ' + Bus::proc(o));
        Q_EMIT changed();
    });
}

void Internet::search()
{
    for (const auto &z : m_network->devices(Sit::Wifi))
        Bus::call(this, {Sit::Service, z, Sit::Wireless}, u"RequestScan"_s, {QVariantMap()});
}

Partitions Internet::passwordPartition(const QString &protection, const QString &secret)
{
    if (protection == u"none"_s)
        return {};
    if (protection == u"owe"_s)
        return {{Security, {{u"key-mgmt"_s, u"owe"_s}}}};
    return {{Security, {{u"key-mgmt"_s, protection == u"sae"_s ? u"sae"_s : u"wpa-psk"_s}, {u"psk"_s, secret}}}};
}

void Internet::attach(const QString &label, const QString &secret)
{
    setError({});
    for (const auto &v : std::as_const(m_networks)) {
        const auto r = v.toMap();
        if (r[u"label"_s] != label)
            continue;
        const QString profile = r[u"profile"_s].toString(), accessPoint = r[u"accessPoint"_s].toString(), protection = r[u"protection"_s].toString();
        if (profile.isEmpty())
            return establish(label, protection, secret, accessPoint, false);
        m_waitingOn = label;
        remember(m_network->devices(Sit::Wifi).value(0));
        Q_EMIT changed();
        const auto turn_on = [this, profile, accessPoint] {
            m_network->turn_on(this, profile, m_network->devices(Sit::Wifi).value(0), accessPoint, [this](const QDBusMessage &o) {
                if (Bus::failed(o))
                    return hasFailed(Bus::proc(o));
                track(o.arguments().value(0).value<QDBusObjectPath>().path(), {});
            });
        };
        if (secret.isEmpty())
            return turn_on();
        Partitions newer = m_network->profiles().value(profile);
        newer[Security].insert(u"psk"_s, secret);
        return m_network->modify(this, profile, newer, [this, turn_on](const QDBusMessage &o) { Bus::failed(o) ? hasFailed(Bus::proc(o)) : turn_on(); });
    }
}

void Internet::remember(const QString &devices)
{
    const QString ted = m_network->tree().link(devices, Sit::Devices, u"ActiveConnection"_s);
    m_before = m_network->tree().link(ted, Sit::IsActive, u"Connection"_s);
    m_previousDevice = devices;
}

void Internet::connectHidden(const QString &label, const QString &protection, const QString &secret)
{
    setError({});
    establish(label, protection, secret, {}, true);
}

void Internet::connectEnterprise(const QString &label, const QString &eap, const QString &identity, const QString &password, const QString &anonymousIdentity, const QString &domainMatch)
{
    setError({});
    const QString devices = m_network->devices(Sit::Wifi).value(0);
    if (devices.isEmpty())
        return;
    QString accessPoint;
    for (const auto &v : std::as_const(m_networks))
        if (v.toMap()[u"label"_s] == label) {
            accessPoint = v.toMap()[u"accessPoint"_s].toString();
            break;
        }
    m_waitingOn = label;
    remember(devices);
    Q_EMIT changed();
    Partitions s;
    s[Connection_] = {{u"id"_s, label}, {u"type"_s, Radio}};
    s[Radio] = {{u"ssid"_s, label.toUtf8()}, {u"mode"_s, u"infrastructure"_s}};
    s[Security] = {{u"key-mgmt"_s, u"wpa-eap"_s}};
    QVariantMap eapMap{{u"eap"_s, QStringList{eap.isEmpty() ? u"peap"_s : eap}},
                       {u"identity"_s, identity},
                       {u"password"_s, password},
                       {u"phase2-auth"_s, eap == u"ttls"_s ? u"pap"_s : u"mschapv2"_s}};
    if (!anonymousIdentity.trimmed().isEmpty())
        eapMap.insert(u"anonymous-identity"_s, anonymousIdentity.trimmed());
    if (!domainMatch.trimmed().isEmpty())
        eapMap.insert(u"domain-suffix-match"_s, domainMatch.trimmed());
    s[u"802-1x"_s] = eapMap;
    Bus::call(this, {Sit::Service, Sit::PathBar, Sit::Service}, u"AddAndActivateConnection"_s,
              {QVariant::fromValue(s), QVariant::fromValue(QDBusObjectPath(devices)), QVariant::fromValue(QDBusObjectPath(accessPoint.isEmpty() ? u"/"_s : accessPoint))},
              [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            return hasFailed(Bus::proc(o));
        track(o.arguments().value(1).value<QDBusObjectPath>().path(), o.arguments().value(0).value<QDBusObjectPath>().path());
    });
}

void Internet::startHotspot(const QString &name, const QString &password)
{
    setError({});
    const QString devices = m_network->devices(Sit::Wifi).value(0);
    if (devices.isEmpty())
        return;
    const QString ssid = name.trimmed().isEmpty() ? u"Leven OS"_s : name.trimmed();
    m_hotspotName = ssid;
    m_hotspotPassword = password;
    Partitions s;
    s[Connection_] = {{u"id"_s, u"Hotspot"_s}, {u"type"_s, Radio}, {u"autoconnect"_s, false}};
    s[Radio] = {{u"ssid"_s, ssid.toUtf8()}, {u"mode"_s, u"ap"_s}, {u"band"_s, u"bg"_s}};
    s[Security] = {{u"key-mgmt"_s, u"wpa-psk"_s}, {u"psk"_s, password}};
    s[u"ipv4"_s] = {{u"method"_s, u"shared"_s}};
    s[u"ipv6"_s] = {{u"method"_s, u"ignore"_s}};
    Bus::call(this, {Sit::Service, Sit::PathBar, Sit::Service}, u"AddAndActivateConnection"_s,
              {QVariant::fromValue(s), QVariant::fromValue(QDBusObjectPath(devices)), QVariant::fromValue(QDBusObjectPath(u"/"_s))},
              [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            setError(tr("Hotspot couldn't be started.") + u' ' + Bus::proc(o));
        Q_EMIT changed();
    });
}

void Internet::stopHotspot()
{
    setError({});
    if (!m_hotspotProfile.isEmpty())
        disconnect(m_hotspotProfile);
}

void Internet::establish(const QString &label, const QString &protection, const QString &secret, const QString &accessPoint, bool hiddenOne)
{
    m_waitingOn = label;
    const QString devices = m_network->devices(Sit::Wifi).value(0);
    remember(devices);
    Q_EMIT changed();
    Partitions s = passwordPartition(protection, secret);
    s[Connection_] = {{u"id"_s, label}, {u"type"_s, Radio}};
    s[Radio] = {{u"ssid"_s, label.toUtf8()}, {u"mode"_s, u"infrastructure"_s}};
    if (hiddenOne)
        s[Radio].insert(u"hidden"_s, true);
    Bus::call(this, {Sit::Service, Sit::PathBar, Sit::Service}, u"AddAndActivateConnection"_s,
                      {QVariant::fromValue(s), QVariant::fromValue(QDBusObjectPath(devices)), QVariant::fromValue(QDBusObjectPath(accessPoint.isEmpty() ? u"/"_s : accessPoint))},
                      [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            return hasFailed(Bus::proc(o));
        track(o.arguments().value(1).value<QDBusObjectPath>().path(), o.arguments().value(0).value<QDBusObjectPath>().path());
    });
}

void Internet::connectCable(const QString &devices)
{
    setError({});
    // Without a given network NetworkManager picks one itself
    m_network->turn_on(this, {}, devices, {}, [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            setError(tr("The cable couldn't be connected.") + u' ' + Bus::proc(o));
    });
}

void Internet::track(const QString &is_active, const QString &newProfile)
{
    m_tracked = is_active;
    m_fresh = newProfile;
    if (const uint st = m_network->status(is_active); st == Sit::TurnedOn || st == Sit::TurnedOff)
        turnedOut(is_active, st, 0);
}

void Internet::turnedOut(const QString &is_active, uint status, uint reason)
{
    if (m_tracked.isEmpty() || is_active != m_tracked || (status != Sit::TurnedOn && status != Sit::TurnedOff))
        return;
    if (status == Sit::TurnedOn) {
        m_tracked.clear();
        m_fresh.clear();
        m_before.clear();
        m_waitingOn.clear();
        Q_EMIT changed();
        return;
    }
    const QString label = m_waitingOn;
    // 9 = password missing, 10 = login refused; device reasons 7-11 = the same from Wi-Fi
    const auto devices = m_network->tree().value(m_network->devices(Sit::Wifi).value(0), Sit::Devices, u"StateReason"_s);
    uint deviceReason = 0;
    if (devices.canConvert<QDBusArgument>()) {
        const auto a = devices.value<QDBusArgument>();
        uint st = 0;
        a.beginStructure();
        a >> st >> deviceReason;
        a.endStructure();
    }
    const bool secret = reason == 9 || reason == 10 || (deviceReason >= 7 && deviceReason <= 11);
    hasFailed(secret ? tr("The password is probably wrong.") : reason == 2 ? QString() : tr("The network is too far away or doesn't respond."));
    if (secret)
        Q_EMIT wrongPassword(label);
}

void Internet::hasFailed(const QString &proc)
{
    const QString label = m_waitingOn, fresh = m_fresh, back = m_before;
    m_tracked.clear();
    m_fresh.clear();
    m_before.clear();
    m_waitingOn.clear();
    if (!proc.isEmpty())
        setError(tr("Couldn't connect to %1.").arg(label) + u' ' + proc);
    if (!fresh.isEmpty())
        m_network->erase(this, fresh, {});
    if (!back.isEmpty())
        m_network->turn_on(this, back, m_previousDevice, {}, {});
    Q_EMIT changed();
}

void Internet::disconnect(const QString &profile)
{
    setError({});
    m_network->turnOff(this, m_network->is_active(profile), [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            setError(tr("Couldn't disconnect.") + u' ' + Bus::proc(o));
    });
}

void Internet::forget(const QString &profile)
{
    setError({});
    m_network->erase(this, profile, [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            setError(tr("The network couldn't be forgotten.") + u' ' + Bus::proc(o));
    });
}

void Internet::setError(const QString &text)
{
    if (text == m_error)
        return;
    m_error = text;
    Q_EMIT errorChanged();
}
