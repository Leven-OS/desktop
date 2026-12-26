// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "bluetooth.h"
#include <algorithm>

using namespace Qt::StringLiterals;

static const QString Service = u"org.bluez"_s, Adapter = u"org.bluez.Adapter1"_s, Devices = u"org.bluez.Device1"_s, Battery = u"org.bluez.Battery1"_s;

Bluetooth::Bluetooth(QObject *parent) : QObject(parent), m_tree(Service, u"/"_s), m_pairing(this)
{
    connect(&m_tree, &Tree::changed, this, &Bluetooth::build);
    connect(&m_pairing, &Pairing::cancelled, this, [this] {
        if (!m_workingOn.isEmpty())
            Bus::call(this, {Service, m_workingOn, Devices}, u"CancelPairing"_s);
    });
}

Bluetooth::~Bluetooth() = default;

bool Bluetooth::is_on() const { return m_tree.value(m_adapter, Adapter, u"Powered"_s).toBool(); }
bool Bluetooth::isSearching() const { return m_tree.value(m_adapter, Adapter, u"Discovering"_s).toBool(); }
QString Bluetooth::name() const { return m_tree.value(m_adapter, Adapter, u"Alias"_s).toString(); }
QString Bluetooth::label(const QString &path) const { return m_tree.value(path, Devices, u"Alias"_s).toString(); }

// BlueZ sends icon names by device type
static QString character(const QString &icon)
{
    if (icon.startsWith("audio"_L1))
        return icon.contains("head"_L1) ? u"headphones"_s : u"speaker"_s;
    if (icon == "phone"_L1)
        return u"phone"_s;
    if (icon == "input-keyboard"_L1)
        return u"keyboard"_s;
    if (icon == "input-mouse"_L1 || icon == "input-tablet"_L1)
        return u"mouse"_s;
    if (icon == "input-gaming"_L1)
        return u"driver"_s;
    if (icon == "computer"_L1 || icon.startsWith("video"_L1))
        return u"screen"_s;
    return u"bluetooth"_s;
}

void Bluetooth::build()
{
    m_adapter = m_tree.paths(Adapter).value(0);
    if (!m_adapter.isEmpty() && !m_written) {
        m_written = true;
        m_pairing.write(true);
    } else if (m_adapter.isEmpty()) {
        m_written = false;
    }
    m_mine.clear();
    m_foundItem.clear();
    for (const auto &c : is_on() ? m_tree.paths(Devices) : QStringList()) {
        if (!c.startsWith(m_adapter + u'/'))
            continue;
        const auto h = [&](const QString &j) { return m_tree.value(c, Devices, j); };
        const bool ours = h(u"Paired"_s).toBool() || h(u"Trusted"_s).toBool();
        if (!ours && h(u"Name"_s).toString().isEmpty())
            continue;
        const QVariant battery = m_tree.value(c, Battery, u"Percentage"_s);
        const QVariantMap r{{u"path"_s, c}, {u"label"_s, h(u"Alias"_s)}, {u"character"_s, character(h(u"Icon"_s).toString())}, {u"battery"_s, battery.isValid() ? battery.toInt() : -1},
                            {u"is_attached"_s, h(u"Connected"_s)}, {u"working"_s, c == m_workingOn}, {u"strength"_s, h(u"RSSI"_s).isValid() ? h(u"RSSI"_s).toInt() : -200}};
        (ours ? m_mine : m_foundItem) << r;
    }
    const auto byName = [](const QVariant &a, const QVariant &b) {
        const auto x = a.toMap(), y = b.toMap();
        return x[u"is_attached"_s] != y[u"is_attached"_s] ? x[u"is_attached"_s].toBool() : x[u"label"_s].toString().localeAwareCompare(y[u"label"_s].toString()) < 0;
    };
    std::sort(m_mine.begin(), m_mine.end(), byName);
    std::sort(m_foundItem.begin(), m_foundItem.end(), byName);
    if (m_wantsSearch && is_on() && !isSearching())
        search(true);
    Q_EMIT changed();
}

void Bluetooth::toggle(bool yes)
{
    setError({});
    Bus::call(this, {Service, m_adapter, u"org.freedesktop.DBus.Properties"_s}, u"Set"_s, {Adapter, u"Powered"_s, QVariant::fromValue(QDBusVariant(yes))}, [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            setError(o.errorMessage().contains("rfkill"_L1, Qt::CaseInsensitive) || o.errorName().endsWith(".Blocked"_L1)
                            ? tr("Bluetooth is blocked by a switch on the computer or by airplane mode.") : tr("Bluetooth couldn't be switched.") + u' ' + Bus::proc(o));
        Q_EMIT changed();
    });
}

void Bluetooth::search(bool yes)
{
    const bool newer = yes != m_wantsSearch;
    m_wantsSearch = yes;
    if (m_adapter.isEmpty() || !is_on() || (yes && !newer))
        return;
    Bus::call(this, {Service, m_adapter, Adapter}, yes ? u"StartDiscovery"_s : u"StopDiscovery"_s);
}

void Bluetooth::pair(const QString &path)
{
    if (!m_workingOn.isEmpty())
        return;
    setError({});
    const QString name = label(path);
    m_workingOn = path;
    build();
    Bus::call(this, {Service, path, Devices}, u"Pair"_s, {}, [this, path, name](const QDBusMessage &o) {
        m_workingOn.clear();
        m_pairing.end();
        if (Bus::failed(o)) {
            const QString d = o.errorName();
            if (!d.endsWith("AuthenticationCanceled"_L1) && !d.endsWith("AuthenticationRejected"_L1))
                setError(tr("Couldn't pair %1.").arg(name) + u' '
                            + (d.endsWith("AuthenticationFailed"_L1) ? tr("The code doesn't match.") : d.endsWith("AuthenticationTimeout"_L1) || d.endsWith("ConnectionAttemptFailed"_L1) ? tr("Check that it's on and in pairing mode.") : Bus::proc(o)));
            return build();
        }
        Bus::call(this, {Service, path, u"org.freedesktop.DBus.Properties"_s}, u"Set"_s, {Devices, u"Trusted"_s, QVariant::fromValue(QDBusVariant(true))});
        attach(path, true);
    });
}

void Bluetooth::attach(const QString &path, bool yes)
{
    setError({});
    const QString name = label(path);
    m_workingOn = path;
    build();
    Bus::call(this, {Service, path, Devices}, yes ? u"Connect"_s : u"Disconnect"_s, {}, [this, name, yes](const QDBusMessage &o) {
        m_workingOn.clear();
        if (Bus::failed(o))
            setError(yes ? tr("Couldn't connect %1.").arg(name) + u' ' + tr("Check that it's on and close enough.") : tr("Couldn't disconnect %1.").arg(name));
        build();
    });
}

void Bluetooth::forget(const QString &path)
{
    setError({});
    Bus::call(this, {Service, m_adapter, Adapter}, u"RemoveDevice"_s, {QVariant::fromValue(QDBusObjectPath(path))}, [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            setError(tr("The device couldn't be forgotten.") + u' ' + Bus::proc(o));
    });
}

void Bluetooth::setError(const QString &text)
{
    m_error = text;
    Q_EMIT changed();
}
