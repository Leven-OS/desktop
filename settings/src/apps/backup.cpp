// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "backup.h"
#include "bus.h"
#include <KIO/OpenUrlJob>
#include <QJsonDocument>
#include <QJsonObject>

using namespace Qt::StringLiterals;

static const Bus::Goal Shell{QStringLiteral(PROJECT_ID ".Shell"), u"/Backups"_s, QStringLiteral(PROJECT_ID ".Backups")};

Backups::Backups(QObject *parent) : QObject(parent)
{
    auto s = QDBusConnection::sessionBus();
    s.connect(Shell.service, Shell.path, Shell.iface, u"changed"_s, this, SLOT(arrived(QString)));
    Bus::call(this, Shell, u"status"_s, {}, [this](const QDBusMessage &o) {
        if (!Bus::failed(o))
            return arrived(o.arguments().value(0).toString());
        m_loaded = true;
        Q_EMIT changed();
    }, s);
}

void Backups::arrived(const QString &status)
{
    m_status = QJsonDocument::fromJson(status.toUtf8()).object().toVariantMap();
    m_loaded = m_available = true;
    Q_EMIT changed();
}

void Backups::invoke(const QString &method_name, const QVariantList &values)
{
    Bus::call(this, Shell, method_name, values, [method_name](const QDBusMessage &o) {
        if (Bus::failed(o))
            qWarning("Backups: %s failed: %s", qUtf8Printable(method_name), qUtf8Printable(o.errorMessage()));
    }, QDBusConnection::sessionBus());
}

void Backups::open_up()
{
    const QString path = m_status[u"backupLocation"_s].toString();
    if (!path.isEmpty())
        (new KIO::OpenUrlJob(QUrl::fromLocalFile(path)))->start();
}

void Backups::openFile(const QString &path) { (new KIO::OpenUrlJob(QUrl::fromLocalFile(path)))->start(); }
