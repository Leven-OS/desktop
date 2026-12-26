// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "network.h"
#include <QCoreApplication>
#include <QSet>

using namespace Qt::StringLiterals;

Sit *Sit::shared()
{
    static auto *network = [] { auto *s = new Sit; s->setParent(qApp); return s; }();
    return network;
}

// The /org/freedesktop root is also used by libnm
Sit::Sit() : m_tree(Service, u"/org/freedesktop"_s)
{
    connect(&m_tree, &Tree::changed, this, [this] { loadProfiles(); Q_EMIT changed(); });
    connect(&m_tree, &Tree::removed, this, [this](const QString &path, const QStringList &iface) {
        // A failed connection is removed so fast that its last state may not arrive
        if (iface.contains(IsActive))
            Q_EMIT connection(path, TurnedOff, 0);
    });
    auto s = QDBusConnection::systemBus();
    s.connect(Service, QString(), IsActive, u"StateChanged"_s, this, SLOT(connectionChange(uint,uint,QDBusMessage)));
    s.connect(Service, QString(), SavedLook, u"Updated"_s, this, SLOT(savedChange(QDBusMessage)));
}

void Sit::loadProfiles()
{
    const auto paths = m_tree.paths(SavedLook);
    const QSet<QString> ted(paths.cbegin(), paths.cend());
    for (const auto &c : m_known - ted)
        m_profiles.remove(c);
    const auto newer = ted - m_known;
    m_known = ted;
    for (const auto &c : newer)
        loadProfile(c);
}

void Sit::loadProfile(const QString &path)
{
    ++m_waitingOn;
    Bus::call(this, {Service, path, SavedLook}, u"GetSettings"_s, {}, [this, path](const QDBusMessage &o) {
        --m_waitingOn;
        // The service does not give out other users' networks
        if (!Bus::failed(o) && m_known.contains(path))
            m_profiles.insert(path, qdbus_cast<Partitions>(o.arguments().value(0)));
        if (m_waitingOn == 0)
            Q_EMIT changed();
    });
}

void Sit::savedChange(const QDBusMessage &z) { if (m_known.contains(z.path())) loadProfile(z.path()); }

void Sit::connectionChange(uint status, uint reason, const QDBusMessage &z) { Q_EMIT connection(z.path(), status, reason); }

QString Sit::is_active(const QString &profile) const
{
    for (const auto &a : m_tree.paths(IsActive))
        if (m_tree.link(a, IsActive, u"Connection"_s) == profile && status(a) != TurnedOff)
            return a;
    return {};
}

QStringList Sit::devices(Kind kind) const
{
    QStringList s;
    for (const auto &z : m_tree.paths(Devices))
        // 10 = device not managed by NetworkManager
        if (m_tree.value(z, Devices, u"DeviceType"_s).toUInt() == uint(kind) && m_tree.value(z, Devices, u"State"_s).toUInt() > 10)
            s << z;
    return s;
}

QString Sit::main() const { return m_tree.link(m_tree.link(PathBar, Service, u"PrimaryConnection"_s), IsActive, u"Connection"_s); }

void Sit::modify(QObject *who, const QString &profile, const Partitions &newer, const Bus::Answer &done)
{
    Bus::call(who, {Service, profile, SavedLook}, u"Update"_s, {QVariant::fromValue(newer)}, done);
}

static QVariant goal(const QString &path) { return QVariant::fromValue(QDBusObjectPath(path.isEmpty() ? u"/"_s : path)); }

void Sit::turn_on(QObject *who, const QString &profile, const QString &devices, const QString &accessPoint, const Bus::Answer &done)
{
    Bus::call(who, {Service, PathBar, Service}, u"ActivateConnection"_s, {goal(profile), goal(devices), goal(accessPoint)}, done);
}

void Sit::turnOff(QObject *who, const QString &is_active, const Bus::Answer &done)
{
    Bus::call(who, {Service, PathBar, Service}, u"DeactivateConnection"_s, {goal(is_active)}, done);
}

void Sit::erase(QObject *who, const QString &profile, const Bus::Answer &done)
{
    Bus::call(who, {Service, profile, SavedLook}, u"Delete"_s, {}, done);
}
