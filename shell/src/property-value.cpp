// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "property-value.h"
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>

using namespace Qt::StringLiterals;

static const QString Properties = u"org.freedesktop.DBus.Properties"_s;

PropertyValue::PropertyValue(QObject *parent, const QDBusConnection &bus) : QObject(parent), m_bus(bus) {}

void PropertyValue::componentComplete()
{
    if (!m_bus.isConnected())
        return;
    m_condition = m_onlyWhen.isEmpty();
    m_bus.connect(m_service, m_path, Properties, u"PropertiesChanged"_s, this, SLOT(change(QString,QVariantMap,QStringList)));
    m_bus.connect(m_service, u"/"_s, u"org.freedesktop.DBus.ObjectManager"_s, u"InterfacesAdded"_s, this, SLOT(load()));
    auto *watcher = new QDBusServiceWatcher(m_service, m_bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &, const QString &, const QString &fresh) {
        if (!fresh.isEmpty())
            return load();
        m_value = {};
        Q_EMIT changed();
    });
    load();
}

void PropertyValue::load()
{
    auto m = QDBusMessage::createMethodCall(m_service, m_path, Properties, u"GetAll"_s);
    m.setArguments({m_iface});
    m.setAutoStartService(false);
    auto *waiting = new QDBusPendingCallWatcher(m_bus.asyncCall(m, 3000), this);
    connect(waiting, &QDBusPendingCallWatcher::finished, this, [this, waiting] {
        const QDBusPendingReply<QVariantMap> answer = *waiting;
        waiting->deleteLater();
        // Missing service = no such device, not an error
        if (answer.isError()) {
            m_value = {};
            Q_EMIT changed();
        } else {
            receive(answer.value());
        }
    });
}

void PropertyValue::receive(const QVariantMap &values)
{
    if (values.contains(m_name))
        m_value = values.value(m_name);
    if (!m_onlyWhen.isEmpty() && values.contains(m_onlyWhen)) {
        // RadioFlags are bits, the first is Wi-Fi; a boolean gives the same result
        m_condition = values.value(m_onlyWhen).toUInt() & 1;
    }
    Q_EMIT changed();
}

void PropertyValue::change(const QString &iface, const QVariantMap &values, const QStringList &invalidated)
{
    if (iface != m_iface)
        return;
    if (invalidated.contains(m_name))
        load();
    else
        receive(values);
}

void PropertyValue::apply(const QVariant &value)
{
    auto m = QDBusMessage::createMethodCall(m_service, m_path, Properties, u"Set"_s);
    m.setArguments({m_iface, m_name, QVariant::fromValue(QDBusVariant(value))});
    auto *waiting = new QDBusPendingCallWatcher(m_bus.asyncCall(m), this);
    connect(waiting, &QDBusPendingCallWatcher::finished, this, [this, waiting] {
        if (waiting->isError())
            qWarning("Could not change %s: %s", qUtf8Printable(m_name), qUtf8Printable(waiting->error().message()));
        waiting->deleteLater();
    });
}
