// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "mice.h"
#include <KConfigGroup>
#include <KSharedConfig>
#include <QDBusPendingCall>
#include <memory>

using namespace Qt::StringLiterals;

static const QString KWin = u"org.kde.KWin"_s, Root = u"/org/kde/KWin/InputDevice"_s, Administrator = u"org.kde.KWin.InputDeviceManager"_s,
                     Devices = u"org.kde.KWin.InputDevice"_s, Properties = u"org.freedesktop.DBus.Properties"_s;

Mice::Mice(QObject *parent) : QObject(parent)
{
    auto s = QDBusConnection::sessionBus();
    s.connect(KWin, Root, Administrator, u"deviceAdded"_s, this, SLOT(load()));
    s.connect(KWin, Root, Administrator, u"deviceRemoved"_s, this, SLOT(load()));
    m_middleClickPaste = KSharedConfig::openConfig(u"kwinrc"_s, KConfig::NoGlobals)->group(u"Wayland"_s).readEntry("EnablePrimarySelection", true);
    const auto kde = KSharedConfig::openConfig(u"kdeglobals"_s, KConfig::NoGlobals)->group(u"KDE"_s);
    m_doubleClickInterval = kde.readEntry("DoubleClickInterval", 400);
    m_singleClick = kde.readEntry("SingleClick", false);
    load();
}

void Mice::setDoubleClickInterval(int ms)
{
    const int v = qBound(100, ms, 1200);
    if (m_doubleClickInterval == v)
        return;
    auto cfg = KSharedConfig::openConfig(u"kdeglobals"_s, KConfig::NoGlobals);
    cfg->group(u"KDE"_s).writeEntry("DoubleClickInterval", v);
    cfg->sync();
    m_doubleClickInterval = v;
    Q_EMIT changed();
}

void Mice::setSingleClick(bool yes)
{
    if (m_singleClick == yes)
        return;
    auto cfg = KSharedConfig::openConfig(u"kdeglobals"_s, KConfig::NoGlobals);
    cfg->group(u"KDE"_s).writeEntry("SingleClick", yes);
    cfg->sync();
    m_singleClick = yes;
    Q_EMIT changed();
}

void Mice::setMiddleClickPaste(bool yes)
{
    if (m_middleClickPaste == yes)
        return;
    auto cfg = KSharedConfig::openConfig(u"kwinrc"_s, KConfig::NoGlobals);
    cfg->group(u"Wayland"_s).writeEntry("EnablePrimarySelection", yes);
    if (!cfg->sync()) {
        m_error = tr("The change couldn't be saved. The disk may be full.");
        Q_EMIT changed();
        return;
    }
    m_middleClickPaste = yes;
    Q_EMIT changed();
    QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(KWin, u"/KWin"_s, KWin, u"reconfigure"_s));
}

void Mice::load()
{
    const int roundNumber = ++m_roundNumber;
    Bus::call(this, {KWin, Root, Properties}, u"Get"_s, {Administrator, u"devicesSysNames"_s}, [this, roundNumber](const QDBusMessage &o) {
        if (roundNumber != m_roundNumber)
            return;
        const QStringList names = o.arguments().value(0).value<QDBusVariant>().variant().toStringList();
        if (Bus::failed(o) || names.isEmpty()) {
            m_devices.clear();
            m_loaded = true;
            Q_EMIT changed();
            return;
        }
        auto newer = std::make_shared<QMap<QString, QVariantMap>>();
        auto tablet = std::make_shared<bool>(false);
        auto touchscreen = std::make_shared<bool>(false);
        auto remaining = std::make_shared<qsizetype>(names.size());
        for (const QString &j : names)
            Bus::call(this, {KWin, Root + u'/' + j, Properties}, u"GetAll"_s, {Devices}, [this, roundNumber, newer, tablet, touchscreen, remaining, j](const QDBusMessage &o) {
                if (!Bus::failed(o)) {
                    const auto v = qdbus_cast<QVariantMap>(o.arguments().value(0));
                    if (v[u"pointer"_s].toBool())
                        newer->insert(j, v);
                    if (v[u"tabletTool"_s].toBool() || v[u"tabletPad"_s].toBool())
                        *tablet = true;
                    if (v[u"touch"_s].toBool())
                        *touchscreen = true;
                }
                if (--*remaining || roundNumber != m_roundNumber)
                    return;
                m_devices = *newer;
                m_hasTablet = *tablet;
                m_hasTouchscreen = *touchscreen;
                m_loaded = true;
                Q_EMIT changed();
            }, QDBusConnection::sessionBus());
    }, QDBusConnection::sessionBus());
}

QVariantMap Mice::first(bool touchpad) const
{
    QVariantMap fallback;
    for (const auto &v : m_devices)
        if (v[u"touchpad"_s].toBool() == touchpad) {
            // Keyboards with a wheel also report as mice, a real mouse takes priority
            if (!v[u"alphaNumericKeyboard"_s].toBool())
                return v;
            fallback = v;
        }
    return fallback;
}

void Mice::apply(bool touchpad, const QString &propertyValue, const QVariant &value)
{
    for (auto it = m_devices.begin(); it != m_devices.end(); ++it) {
        if (it.value()[u"touchpad"_s].toBool() != touchpad || !it.value().contains(propertyValue))
            continue;
        // QML sends an integer even where KWin expects a double
        QVariant h = value;
        h.convert(it.value()[propertyValue].metaType());
        it.value()[propertyValue] = h;
        Bus::call(this, {KWin, Root + u'/' + it.key(), Properties}, u"Set"_s, {Devices, propertyValue, QVariant::fromValue(QDBusVariant(h))}, [this](const QDBusMessage &o) {
            if (!Bus::failed(o))
                return;
            m_error = tr("The change didn't work. Try unplugging the device and plugging it in again.");
            load();
        }, QDBusConnection::sessionBus());
    }
    Q_EMIT changed();
}
