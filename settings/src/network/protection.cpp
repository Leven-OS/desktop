// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "protection.h"
#include <QRegularExpression>
#include <QSet>

using namespace Qt::StringLiterals;

static const QString Service = u"org.fedoraproject.FirewallD1"_s, PathBar = u"/org/fedoraproject/FirewallD1"_s;
static const QString Zone = u"org.fedoraproject.FirewallD1.zone"_s, Permanent = u"org.fedoraproject.FirewallD1.config.zone"_s;
static const QString General = u"connection"_s;

namespace
{
struct KnownNetwork { QString id; QStringList services; const char *label, *description; };
}

// Services a user knows by name; those unknown to firewalld are not shown
static const QList<KnownNetwork> Known = {
    {u"sharing"_s, {u"samba"_s}, QT_TRANSLATE_NOOP("Protection", "File sharing"), QT_TRANSLATE_NOOP("Protection", "Other computers can open folders you share.")},
    {u"searching"_s, {u"mdns"_s}, QT_TRANSLATE_NOOP("Protection", "Finding devices"), QT_TRANSLATE_NOOP("Protection", "This computer and printers, TVs or speakers can find each other.")},
    {u"printing"_s, {u"ipp"_s}, QT_TRANSLATE_NOOP("Protection", "Shared printer"), QT_TRANSLATE_NOOP("Protection", "Others can print on a printer connected to this computer.")},
    {u"phone"_s, {u"kdeconnect"_s}, QT_TRANSLATE_NOOP("Protection", "Phone"), QT_TRANSLATE_NOOP("Protection", "Connects your phone through KDE Connect.")},
    {u"area"_s, {u"rdp"_s}, QT_TRANSLATE_NOOP("Protection", "Remote desktop"), QT_TRANSLATE_NOOP("Protection", "You can control this computer from another one.")},
    {u"games"_s, {u"steam-streaming"_s}, QT_TRANSLATE_NOOP("Protection", "Games from Steam"), QT_TRANSLATE_NOOP("Protection", "Streams games to a TV or another computer.")},
    {u"web"_s, {u"http"_s, u"https"_s}, QT_TRANSLATE_NOOP("Protection", "Web server"), QT_TRANSLATE_NOOP("Protection", "Others can open web pages that run on this computer.")},
    {u"ssh"_s, {u"ssh"_s}, QT_TRANSLATE_NOOP("Protection", "Remote command line (SSH)"), QT_TRANSLATE_NOOP("Protection", "For administrators. Leave it off if you don't use it.")},
};

Protection::Protection(QObject *parent) : QObject(parent), m_network(Sit::shared())
{
    m_reading.setSingleShot(true);
    m_reading.setInterval(60);
    connect(&m_reading, &QTimer::timeout, this, &Protection::load);
    connect(m_network, &Sit::changed, this, [this] {
        const QString zone = m_network->profiles().value(m_network->main()).value(General)[u"zone"_s].toString();
        if (m_loaded && m_isRunning && (zone.isEmpty() ? m_defaults : zone) != m_zone)
            again();
        else
            Q_EMIT changed();
    });
    Bus::watch(this, Service, [this](bool isHere) {
        if (isHere)
            return again();
        ++m_roundNumber;
        m_isRunning = false;
        m_loaded = true;
        Q_EMIT changed();
    });
    auto s = QDBusConnection::systemBus();
    for (const auto &signal : {u"ServiceAdded"_s, u"ServiceRemoved"_s, u"PortAdded"_s, u"PortRemoved"_s, u"ZoneOfInterfaceChanged"_s, u"ZoneChanged"_s})
        s.connect(Service, PathBar, Zone, signal, this, SLOT(again()));
    for (const auto &signal : {u"DefaultZoneChanged"_s, u"Reloaded"_s})
        s.connect(Service, PathBar, Service, signal, this, SLOT(again()));
    s.connect(Service, QString(), Permanent, u"Updated"_s, this, SLOT(again()));
}

QString Protection::network() const
{
    const auto p = m_network->profiles().value(m_network->main()).value(General);
    return p[u"id"_s].toString();
}

void Protection::load()
{
    const int roundNumber = ++m_roundNumber;
    m_waiting = 2;
    Bus::call(this, {Service, PathBar, Service}, u"getDefaultZone"_s, {}, [this, roundNumber](const QDBusMessage &o) {
        if (roundNumber != m_roundNumber)
            return;
        if (Bus::failed(o)) {
            ++m_roundNumber;
            m_isRunning = false;
            m_loaded = true;
            Q_EMIT changed();
            return;
        }
        m_isRunning = true;
        m_defaults = o.arguments().value(0).toString();
        const QString zone = m_network->profiles().value(m_network->main()).value(General)[u"zone"_s].toString();
        m_zone = zone.isEmpty() ? m_defaults : zone;
        readZone(roundNumber);
        done(roundNumber);
    });
    Bus::call(this, {Service, PathBar, Service}, u"listServices"_s, {}, [this, roundNumber](const QDBusMessage &o) {
        if (roundNumber != m_roundNumber)
            return;
        m_knownServices = o.arguments().value(0).toStringList();
        done(roundNumber);
    });
}

static QList<QStringList> pairs(const QVariant &v)
{
    QList<QStringList> s;
    if (!v.canConvert<QDBusArgument>())
        return s;
    const auto a = v.value<QDBusArgument>();
    a.beginArray();
    while (!a.atEnd()) {
        QString port, protocol;
        a.beginStructure();
        a >> port >> protocol;
        a.endStructure();
        s << QStringList{port, protocol};
    }
    a.endArray();
    return s;
}

void Protection::readZone(int roundNumber)
{
    const Bus::Goal runningJobs{Service, PathBar, Zone};
    m_waiting += 3;
    Bus::call(this, runningJobs, u"getServices"_s, {m_zone}, [this, roundNumber](const QDBusMessage &o) {
        if (roundNumber == m_roundNumber)
            m_currentServices = o.arguments().value(0).toStringList();
        done(roundNumber);
    });
    Bus::call(this, runningJobs, u"getPorts"_s, {m_zone}, [this, roundNumber](const QDBusMessage &o) {
        if (roundNumber == m_roundNumber)
            m_currentPorts = Bus::failed(o) ? QList<QStringList>() : qdbus_cast<QList<QStringList>>(o.arguments().value(0));
        done(roundNumber);
    });
    Bus::call(this, {Service, PathBar + u"/config"_s, Service + u".config"_s}, u"getZoneByName"_s, {m_zone}, [this, roundNumber](const QDBusMessage &o) {
        if (roundNumber != m_roundNumber)
            return;
        m_permanentZone = Bus::failed(o) ? QString() : o.arguments().value(0).value<QDBusObjectPath>().path();
        m_permanentServices.clear();
        m_permanentPorts.clear();
        if (!m_permanentZone.isEmpty()) {
            m_waiting += 2;
            Bus::call(this, {Service, m_permanentZone, Permanent}, u"getServices"_s, {}, [this, roundNumber](const QDBusMessage &o) {
                if (roundNumber == m_roundNumber)
                    m_permanentServices = o.arguments().value(0).toStringList();
                done(roundNumber);
            });
            Bus::call(this, {Service, m_permanentZone, Permanent}, u"getPorts"_s, {}, [this, roundNumber](const QDBusMessage &o) {
                if (roundNumber == m_roundNumber && !Bus::failed(o))
                    m_permanentPorts = pairs(o.arguments().value(0));
                done(roundNumber);
            });
        }
        done(roundNumber);
    });
}

void Protection::done(int roundNumber)
{
    if (roundNumber != m_roundNumber || --m_waiting > 0)
        return;
    m_loaded = true;
    build();
}

void Protection::build()
{
    m_services.clear();
    m_others.clear();
    m_ports.clear();
    QSet<QString> named;
    const auto allItems = [](const QStringList &wanted, const QStringList &kde) { return std::all_of(wanted.cbegin(), wanted.cend(), [&](const QString &s) { return kde.contains(s); }); };
    for (const auto &z : Known) {
        named.unite(QSet<QString>(z.services.cbegin(), z.services.cend()));
        if (allItems(z.services, m_knownServices))
            m_services << QVariantMap{{u"id"_s, z.id}, {u"label"_s, tr(z.label)}, {u"description"_s, tr(z.description)}, {u"allowed"_s, allItems(z.services, m_currentServices)}, {u"persistent"_s, allItems(z.services, m_permanentServices)}};
    }
    QStringList foreign = m_currentServices + m_permanentServices;
    foreign.removeDuplicates();
    foreign.sort();
    for (const auto &s : std::as_const(foreign))
        if (!named.contains(s))
            m_others << QVariantMap{{u"id"_s, s}, {u"allowed"_s, m_currentServices.contains(s)}, {u"persistent"_s, m_permanentServices.contains(s)}};
    auto allPorts = m_currentPorts;
    for (const auto &p : std::as_const(m_permanentPorts))
        if (!allPorts.contains(p))
            allPorts << p;
    std::sort(allPorts.begin(), allPorts.end(), [](const QStringList &a, const QStringList &b) {
        const int x = a.value(0).section(u'-', 0, 0).toInt(), y = b.value(0).section(u'-', 0, 0).toInt();
        return x != y ? x < y : a.value(1) < b.value(1);
    });
    for (const auto &p : std::as_const(allPorts))
        m_ports << QVariantMap{{u"port"_s, p.value(0)}, {u"protocol"_s, p.value(1)}, {u"is_running"_s, m_currentPorts.contains(p)}, {u"persistent"_s, m_permanentPorts.contains(p)}};
    Q_EMIT changed();
}

QString Protection::inspectPort(const QString &port)
{
    static const QRegularExpression tvar(u"^(\\d{1,5})(?:-(\\d{1,5}))?$"_s);
    const auto m = tvar.match(port);
    const auto applies = [](const QString &c) { return c.toInt() >= 1 && c.toInt() <= 65535 && !c.startsWith(u'0'); };
    if (!m.hasMatch() || !applies(m.captured(1)) || (m.hasCaptured(2) && !applies(m.captured(2))))
        return tr("A number from 1 to 65535, or a range like 6000-6010.");
    if (m.hasCaptured(2) && m.captured(2).toInt() <= m.captured(1).toInt())
        return tr("The range has to go from the lower number to the higher one.");
    return {};
}

void Protection::setSpot(bool homeDevice)
{
    const QString zone = homeDevice ? u"home"_s : u"public"_s, profile = m_network->main();
    if (zone == m_zone || m_working)
        return;
    m_working = true;
    m_error.clear();
    Q_EMIT changed();
    const auto turnedOut = [this](const QDBusMessage &o) { end(Bus::failed(o) ? tr("The network type couldn't be changed.") + u' ' + Bus::proc(o) : QString()); };
    if (profile.isEmpty())
        return Bus::call(this, {Service, PathBar, Service}, u"setDefaultZone"_s, {zone}, turnedOut);
    // The zone belongs to the network, NetworkManager passes it to the firewall
    Partitions newer = m_network->profiles().value(profile);
    newer[General][u"zone"_s] = zone;
    m_network->modify(this, profile, newer, turnedOut);
}

void Protection::setService(const QString &id, bool allow)
{
    QStringList services{id};
    for (const auto &z : Known)
        if (z.id == id)
            services = z.services;
    QList<Rule> p;
    for (const auto &s : std::as_const(services))
        p << Rule{u"Service"_s, {s}};
    alter(p, allow, true);
}

void Protection::addPort(const QString &port, const QString &protocol, bool permanently)
{
    if (inspectPort(port).isEmpty() && (protocol == u"tcp"_s || protocol == u"udp"_s))
        alter({{u"Port"_s, {port, protocol}}}, true, permanently);
}

void Protection::removePort(const QString &port, const QString &protocol) { alter({{u"Port"_s, {port, protocol}}}, false, true); }

void Protection::alter(QList<Rule> rules, bool allow, bool permanently)
{
    if (!m_working) {
        m_working = true;
        m_error.clear();
        Q_EMIT changed();
    }
    if (rules.isEmpty())
        return end({});
    const auto first = rules.takeFirst();
    changeOne(first, allow, permanently, [this, rules, allow, permanently](const QString &error) { error.isEmpty() ? alter(rules, allow, permanently) : end(error); });
}

// Firewalld reports an already set rule as an error, for us it is done
static bool alreadyIs(const QDBusMessage &o, bool allow) { return Bus::failed(o) && o.errorMessage().contains(allow ? "ALREADY_ENABLED"_L1 : "NOT_ENABLED"_L1); }

void Protection::changeOne(const Rule &p, bool allow, bool permanently, const std::function<void(const QString &)> &further)
{
    // Runtime first, then permanent; if the second fails, the first is reverted
    const auto runningJobs = [this, p, zone = m_zone](bool yes, const Bus::Answer &co) {
        QVariantList h{zone};
        for (const auto &v : p.values)
            h << v;
        if (yes)
            h << 0;
        Bus::call(this, {Service, PathBar, Zone}, (yes ? u"add"_s : u"remove"_s) + p.kind, h, co);
    };
    const QString unavailable = allow ? tr("The access couldn't be allowed.") : tr("The access couldn't be blocked.");
    runningJobs(allow, [=, this, permanent = m_permanentZone](const QDBusMessage &o) {
        const bool without = alreadyIs(o, allow);
        if (Bus::failed(o) && !without)
            return further(unavailable + u' ' + Bus::proc(o));
        if (!permanently)
            return further({});
        QVariantList h;
        for (const auto &v : p.values)
            h << v;
        Bus::call(this, {Service, permanent, Permanent}, (allow ? u"add"_s : u"remove"_s) + p.kind, h, [=](const QDBusMessage &o) {
            if (!Bus::failed(o) || alreadyIs(o, allow))
                return further({});
            if (!without)
                runningJobs(!allow, {});
            further(unavailable + u' ' + Bus::proc(o));
        });
    });
}

void Protection::end(const QString &error)
{
    m_working = false;
    m_error = error;
    Q_EMIT changed();
    again();
}
