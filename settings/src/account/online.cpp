// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "online.h"
#include "bus.h"
#include <QDBusConnection>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

using namespace Qt::StringLiterals;

static const Bus::Goal Service{QStringLiteral(PROJECT_ID ".Accounts"), u"/Accounts"_s, QStringLiteral(PROJECT_ID ".Accounts")};

Online::Online(QObject *parent) : QObject(parent)
{
    QDBusConnection::sessionBus().connect(Service.service, Service.path, Service.iface, u"changed"_s, this, SLOT(load()));
    load();
}

void Online::call(const QString &method_name, const QVariantList &values, const Done &done)
{
    Bus::call(this, Service, method_name, values, [done](const QDBusMessage &o) {
        if (Bus::failed(o))
            return done({}, u"service"_s);
        const auto reply = QJsonDocument::fromJson(o.arguments().value(0).toString().toUtf8()).object();
        done(reply.value("ok"_L1), reply.value("error"_L1).toString());
    }, QDBusConnection::sessionBus());
}

void Online::load()
{
    call(u"List"_s, {}, [this](const QJsonValue &ok, const QString &error) {
        m_available = error.isEmpty();
        m_accounts = ok.toArray().toVariantList();
        Q_EMIT changed();
    });
}

void Online::search()
{
    if (m_searching)
        return;
    m_searching = true;
    m_found.clear();
    m_problem.clear();
    Q_EMIT changed();
    call(u"Search"_s, {u"zimaos"_s}, [this](const QJsonValue &ok, const QString &) {
        m_searching = false;
        m_found = ok.toArray().toVariantList();
        Q_EMIT changed();
    });
}

void Online::change(const QString &method_name, const QVariantList &values, const std::function<void()> &then)
{
    m_working = true;
    m_problem.clear();
    Q_EMIT changed();
    call(method_name, values, [this, then](const QJsonValue &, const QString &error) {
        m_working = false;
        m_problem = error;
        Q_EMIT changed();
        load();
        if (error.isEmpty() && then)
            then();
    });
}

void Online::add(const QString &address, const QString &user, const QString &password)
{
    change(u"Add"_s, {u"zimaos"_s, address, user, password}, [this] { Q_EMIT added(); });
}

void Online::reconnect(const QString &id) { change(u"Connect"_s, {id}); }
void Online::setDrive(const QString &id, const QString &drive, bool on) { change(u"SetDrive"_s, {id, drive, on}); }
void Online::remove(const QString &id) { change(u"Remove"_s, {id}); }
