// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "power.h"
#include <KConfigGroup>
#include <KSharedConfig>
#include <QDBusConnectionInterface>
#include <QDBusServiceWatcher>
#include <QDir>
#include <QFile>

using namespace Qt::StringLiterals;

static const Bus::Goal PowerDevil{u"org.kde.Solid.PowerManagement"_s, u"/org/kde/Solid/PowerManagement"_s, u"org.kde.Solid.PowerManagement"_s},
    UPower{u"org.freedesktop.UPower"_s, u"/org/freedesktop/UPower"_s, u"org.freedesktop.UPower"_s},
    Battery{UPower.service, u"/org/freedesktop/UPower/devices/DisplayDevice"_s, u"org.freedesktop.UPower.Device"_s},
    Performance{u"net.hadess.PowerProfiles"_s, u"/net/hadess/PowerProfiles"_s, u"net.hadess.PowerProfiles"_s},
    Login1{u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s};
static const QString Properties = u"org.freedesktop.DBus.Properties"_s;

static KSharedConfig::Ptr locker() { return KSharedConfig::openConfig(u"kscreenlockerrc"_s, KConfig::NoGlobals); }
static KSharedConfig::Ptr file() { return KSharedConfig::openConfig(u"powerdevilrc"_s, KConfig::NoGlobals); }
static KConfigGroup group(const QString &profile, const QString &cast) { return file()->group(profile).group(cast); }

Power::Power(QObject *parent) : QObject(parent)
{
    auto *watcher = new QDBusServiceWatcher(PowerDevil.service, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &, const QString &, const QString &fresh) { m_isRunning = !fresh.isEmpty(); Q_EMIT changed(); });
    m_isRunning = QDBusConnection::sessionBus().interface()->isServiceRegistered(PowerDevil.service);
    Bus::watch(this, UPower.service, [this](bool) { loadBattery(); });
    Bus::watch(this, Performance.service, [this](bool) { loadPerformance(); });
    auto s = QDBusConnection::systemBus();
    s.connect(UPower.service, Battery.path, Properties, u"PropertiesChanged"_s, this, SLOT(loadBattery()));
    s.connect(Performance.service, Performance.path, Properties, u"PropertiesChanged"_s, this, SLOT(loadPerformance()));
    Bus::call(this, Login1, u"CanSuspend"_s, {}, [this](const QDBusMessage &o) {
        if (!Bus::failed(o))
            m_canSuspend = o.arguments().value(0).toString() != u"na"_s && o.arguments().value(0).toString() != u"no"_s;
        Q_EMIT changed();
    });
    loadOptions();
    loadChargeLimit();
    loadKeyboardBacklight();
}

void Power::loadKeyboardBacklight()
{
    static const Bus::Goal Kbd{PowerDevil.service, u"/org/kde/Solid/PowerManagement/Actions/KeyboardBrightnessControl"_s, u"org.kde.Solid.PowerManagement.Actions.KeyboardBrightnessControl"_s};
    Bus::call(this, Kbd, u"keyboardBrightnessMax"_s, {}, [this](const QDBusMessage &o) {
        if (Bus::failed(o) || o.arguments().value(0).toInt() <= 0)
            return;
        m_keyboardBacklightMax = o.arguments().value(0).toInt();
        m_hasKeyboardBacklight = true;
        Bus::call(this, Kbd, u"keyboardBrightness"_s, {}, [this](const QDBusMessage &o2) {
            if (!Bus::failed(o2) && m_keyboardBacklightMax > 0)
                m_keyboardBacklight = qRound(o2.arguments().value(0).toInt() * 100.0 / m_keyboardBacklightMax);
            Q_EMIT changed();
        }, QDBusConnection::sessionBus());
    }, QDBusConnection::sessionBus());
}

void Power::setKeyboardBacklight(int percent)
{
    if (!m_hasKeyboardBacklight || m_keyboardBacklightMax <= 0)
        return;
    m_keyboardBacklight = qBound(0, percent, 100);
    const int raw = qRound(m_keyboardBacklight * m_keyboardBacklightMax / 100.0);
    Q_EMIT changed();
    Bus::call(this, {PowerDevil.service, u"/org/kde/Solid/PowerManagement/Actions/KeyboardBrightnessControl"_s, u"org.kde.Solid.PowerManagement.Actions.KeyboardBrightnessControl"_s},
              u"setKeyboardBrightness"_s, {raw}, {}, QDBusConnection::sessionBus());
}

void Power::loadChargeLimit()
{
    m_hasChargeLimit = false;
    m_chargeLimitPath.clear();
    const QDir ps(u"/sys/class/power_supply"_s);
    for (const QString &entry : ps.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString p = ps.filePath(entry + u"/charge_control_end_threshold"_s);
        QFile f(p);
        if (f.exists() && f.open(QIODevice::ReadOnly)) {
            bool ok = false;
            const int v = QString::fromLatin1(f.readAll()).trimmed().toInt(&ok);
            if (ok && v >= 50 && v <= 100) {
                m_hasChargeLimit = true;
                m_chargeLimitPath = p;
                m_chargeLimit = v;
                break;
            }
        }
    }
    Q_EMIT changed();
}

void Power::setChargeLimit(int percent)
{
    if (!m_hasChargeLimit)
        return;
    const int p = qBound(60, percent, 100);
    // Ask PowerDevil charge threshold helper when available, fallback to direct sysfs write
    QFile f(m_chargeLimitPath);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QByteArray::number(p) + '\n');
        f.close();
        m_chargeLimit = p;
        Q_EMIT changed();
        return;
    }
    auto cfg = file();
    cfg->group(u"BatteryManagement"_s).writeEntry("BatteryStopThreshold", p);
    cfg->sync();
    m_chargeLimit = p;
    Q_EMIT changed();
    Bus::call(this, PowerDevil, u"refreshStatus"_s, {}, {}, QDBusConnection::sessionBus());
}

void Power::loadBattery()
{
    Bus::read(this, UPower, [this](const QVariantMap &v, bool) { m_hasLid = v[u"LidIsPresent"_s].toBool(); Q_EMIT changed(); });
    Bus::read(this, Battery, [this](const QVariantMap &v, bool) { m_battery = v; m_loaded = true; Q_EMIT changed(); });
}

void Power::loadPerformance()
{
    Bus::read(this, Performance, [this](const QVariantMap &v, bool) {
        m_performance = v[u"ActiveProfile"_s].toString();
        m_performanceLevels.clear();
        for (const auto &p : qdbus_cast<QList<QVariantMap>>(v[u"Profiles"_s]))
            m_performanceLevels << p[u"Profile"_s].toString();
        Q_EMIT changed();
    });
}

void Power::loadOptions()
{
    file()->reparseConfiguration();
    // Defaults from PowerDevil 6.6, not in the file until the user changes them
    for (const auto &[profile, dim, suspend] : {std::tuple{u"AC"_s, 600, 900}, {u"Battery"_s, 300, 600}}) {
        const auto d = group(profile, u"Display"_s), u = group(profile, u"SuspendAndShutdown"_s);
        m_options[profile + u"/screen"_s] = d.readEntry("TurnOffDisplayWhenIdle", true) ? d.readEntry("TurnOffDisplayIdleTimeoutSec", dim) : 0;
        m_options[profile + u"/suspend"_s] = u.readEntry("AutoSuspendAction", int(Suspend)) == Nothing ? 0 : u.readEntry("AutoSuspendIdleTimeoutSec", suspend);
    }
    const auto u = group(u"AC"_s, u"SuspendAndShutdown"_s);
    m_options[u"lid"_s] = u.readEntry("LidAction", int(Suspend));
    m_options[u"lidExternal"_s] = u.readEntry("InhibitLidActionWhenExternalMonitorPresent", true) ? 1 : 0;
    m_options[u"button"_s] = u.readEntry("PowerButtonAction", int(Ask));
    // Screen locker defaults: on, after 5 minutes
    locker()->reparseConfiguration();
    const auto l = locker()->group(u"Daemon"_s);
    m_options[u"lock"_s] = l.readEntry("Autolock", true) ? qRound(l.readEntry("Timeout", 5.0) * 60) : 0;
    m_options[u"lockOnResume"_s] = l.readEntry("LockOnResume", true) ? 1 : 0;
    m_options[u"lockGrace"_s] = l.readEntry("LockGrace", 5);
    m_options[u"dimIdle"_s] = group(u"AC"_s, u"Display"_s).readEntry("DimDisplayWhenIdle", true) ? 1 : 0;
}

void Power::apply(const QString &option, int value)
{
    if (option == u"lock"_s || option == u"lockOnResume"_s || option == u"lockGrace"_s) {
        auto l = locker()->group(u"Daemon"_s);
        if (option == u"lock"_s) {
            l.writeEntry("Autolock", value > 0);
            if (value > 0)
                l.writeEntry("Timeout", value / 60);
        } else if (option == u"lockOnResume"_s) {
            l.writeEntry("LockOnResume", value != 0);
        } else {
            l.writeEntry("LockGrace", qBound(0, value, 300));
        }
        if (!locker()->sync())
            m_error = tr("The change couldn't be saved. The disk may be full.");
        loadOptions();
        Q_EMIT changed();
        Bus::call(this, {u"org.freedesktop.ScreenSaver"_s, u"/ScreenSaver"_s, u"org.kde.screensaver"_s}, u"configure"_s, {}, {}, QDBusConnection::sessionBus());
        return;
    }
    if (option == u"dimIdle"_s) {
        for (const auto &p : {u"AC"_s, u"Battery"_s, u"LowBattery"_s})
            group(p, u"Display"_s).writeEntry("DimDisplayWhenIdle", value != 0);
        if (!file()->sync())
            m_error = tr("The change couldn't be saved. The disk may be full.");
        loadOptions();
        Q_EMIT changed();
        Bus::call(this, PowerDevil, u"refreshStatus"_s, {}, {}, QDBusConnection::sessionBus());
        return;
    }
    const QString profile = option.section(u'/', 0, 0), co = option.section(u'/', 1);
    if (co == u"screen"_s) {
        auto d = group(profile, u"Display"_s);
        d.writeEntry("TurnOffDisplayWhenIdle", value > 0);
        if (value > 0)
            d.writeEntry("TurnOffDisplayIdleTimeoutSec", value);
    } else if (co == u"suspend"_s) {
        auto u = group(profile, u"SuspendAndShutdown"_s);
        u.writeEntry("AutoSuspendAction", int(value > 0 ? Suspend : Nothing));
        if (value > 0)
            u.writeEntry("AutoSuspendIdleTimeoutSec", value);
    } else if (option == u"lidExternal"_s) {
        for (const auto &p : {u"AC"_s, u"Battery"_s, u"LowBattery"_s})
            group(p, u"SuspendAndShutdown"_s).writeEntry("InhibitLidActionWhenExternalMonitorPresent", value != 0);
    } else {
        // Lid and power button behave the same on AC and battery
        for (const auto &p : {u"AC"_s, u"Battery"_s, u"LowBattery"_s})
            group(p, u"SuspendAndShutdown"_s).writeEntry(option == u"lid"_s ? "LidAction" : "PowerButtonAction", value);
    }
    if (!file()->sync())
        m_error = tr("The change couldn't be saved. The disk may be full.");
    loadOptions();
    Q_EMIT changed();
    Bus::call(this, PowerDevil, u"refreshStatus"_s, {}, {}, QDBusConnection::sessionBus());
}

void Power::setPerformance(const QString &performance)
{
    Bus::call(this, {Performance.service, Performance.path, Properties}, u"Set"_s, {Performance.iface, u"ActiveProfile"_s, QVariant::fromValue(QDBusVariant(performance))}, [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            m_error = Bus::proc(o);
        loadPerformance();
    });
}

QString Power::duration(int seconds)
{
    const int minutes = qRound(seconds / 60.0);
    if (minutes < 60)
        return tr("%1 min").arg(qMax(1, minutes));
    return minutes % 60 ? tr("%1 h %2 min").arg(minutes / 60).arg(minutes % 60) : tr("%1 h").arg(minutes / 60);
}

QString Power::batteryStatus() const
{
    const int status = m_battery[u"State"_s].toInt();
    const int untilFull = m_battery[u"TimeToFull"_s].toInt(), untilEmpty = m_battery[u"TimeToEmpty"_s].toInt();
    if (status == 4)
        return tr("Fully charged");
    if (status == 1)
        return untilFull > 0 ? tr("Charging, full in %1").arg(duration(untilFull)) : tr("Charging");
    if (status == 2)
        return untilEmpty > 0 ? tr("About %1 left").arg(duration(untilEmpty)) : tr("On battery");
    return tr("Plugged in, not charging");
}
