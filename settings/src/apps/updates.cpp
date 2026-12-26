// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "updates.h"
#include "bus.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <utility>

using namespace Qt::StringLiterals;

static const Bus::Goal Service{QStringLiteral(PROJECT_ID ".Installation"), u"/Installation"_s, QStringLiteral(PROJECT_ID ".Installation")};

Updates::Updates(QObject *parent) : QObject(parent)
{
    QDBusConnection::sessionBus().connect(Service.service, Service.path, Service.iface, u"changed"_s, this, SLOT(load()));
    load();
}

void Updates::invoke(const QString &method_name, const QVariantList &values)
{
    Bus::call(this, Service, method_name, values, [this](const QDBusMessage &) { load(); }, QDBusConnection::sessionBus());
}
void Updates::setAutomatic(bool yes) { invoke(u"setAutomatic"_s, {yes}); }
void Updates::checkNow() { invoke(u"checkNow"_s, {true}); }
void Updates::runUpdate() { invoke(u"runUpdate"_s, {QString()}); }
void Updates::undo(const QString &id) { invoke(u"undo"_s, {id}); }
void Updates::closeError() { invoke(u"forget"_s, {m_failedJob}); }
void Updates::openStore() { QProcess::startDetached(u"leven-store"_s, {}); }

void Updates::load()
{
    // Messages come fast during download, the last one is enough
    if (std::exchange(m_isAsking, true)) {
        m_again = true;
        return;
    }
    Bus::call(this, Service, u"status"_s, {}, [this](const QDBusMessage &o) {
        m_isAsking = false;
        if (!Bus::failed(o) && !o.arguments().isEmpty())
            receive(o.arguments().constFirst().toString());
        if (std::exchange(m_again, false))
            load();
    }, QDBusConnection::sessionBus());
}

void Updates::receive(const QString &json)
{
    m_status = QJsonDocument::fromJson(json.toUtf8()).object().toVariantMap();
    const QVariantMap installed = m_status[u"installed"_s].toMap(), permissions = m_status[u"newPermissions"_s].toMap();
    m_waiting = m_awaitingApproval = 0;
    for (const auto &r : m_status[u"updates"_s].toStringList())
        if (r.startsWith("app/"_L1)) {
            ++m_waiting;
            m_awaitingApproval += permissions.contains(r.section(u'/', 1, 1));
        }
    const qint64 when = m_status[u"checkedAt"_s].toLongLong();
    m_checkedAt = when > 0 ? QDateTime::fromSecsSinceEpoch(when) : QDateTime();
    m_isRunning = false;
    m_ratio = 0;
    m_error.clear();
    QStringList isGoingBack;
    for (const auto &x : m_status[u"tasks"_s].toList()) {
        const auto u = x.toMap();
        if (u[u"kind"_s].toString() != "updates"_L1)
            continue;
        if (u[u"status"_s].toString() == "error"_L1) {
            m_error = u[u"error"_s].toString();
            m_failedJob = u[u"id"_s].toString();
            continue;
        }
        m_isRunning = true;
        m_ratio = std::max(m_ratio, u[u"ratio"_s].toDouble());
        isGoingBack << u[u"id"_s].toString();
    }
    if (m_error.isEmpty())
        m_error = m_status[u"autoError"_s].toString() == "spot"_L1 ? u"spot"_s : QString();
    m_history.clear();
    QStringList seen;
    for (const auto &x : m_status[u"history"_s].toList()) {
        auto h = x.toMap();
        const QString id = h[u"id"_s].toString();
        // Only the last change can be reverted; system-wide apps need an admin
        const auto n = installed[id].toMap();
        h[u"canRestore"_s] = !seen.contains(id) && !n[u"system"_s].toBool() && !h[u"wasRolledBack"_s].toBool() && n[u"fingerprint"_s] == h[u"freshOne"_s];
        h[u"isGoingBack"_s] = isGoingBack.contains(id);
        h[u"when"_s] = QDateTime::fromSecsSinceEpoch(h[u"when"_s].toLongLong());
        seen << id;
        m_history << h;
    }
    m_loaded = true;
    Q_EMIT changed();
}
