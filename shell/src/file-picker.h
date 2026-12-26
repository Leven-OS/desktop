// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDBusAbstractAdaptor>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QVariantMap>

// Open and Save dialogs for third-party programs via xdg-desktop-portal, using Soubory
class FilePicker : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.FileChooser")
public:
    explicit FilePicker(QObject *portal);
public Q_SLOTS:
    uint OpenFile(const QDBusObjectPath &request, const QString &app, const QString &owner, const QString &headline, const QVariantMap &options, const QDBusMessage &message, QVariantMap &result);
    uint SaveFile(const QDBusObjectPath &request, const QString &app, const QString &owner, const QString &headline, const QVariantMap &options, const QDBusMessage &message, QVariantMap &result);
    uint SaveFiles(const QDBusObjectPath &request, const QString &app, const QString &owner, const QString &headline, const QVariantMap &options, const QDBusMessage &message, QVariantMap &result);
private:
    void reveal(const QString &kind, const QDBusObjectPath &request, const QString &owner, const QString &headline, const QVariantMap &options, const QDBusMessage &message);
};

class PortalRequest : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.Request")
public:
    using QObject::QObject;
public Q_SLOTS:
    Q_SCRIPTABLE void Close() { Q_EMIT closeAction(); }
Q_SIGNALS:
    void closeAction();
};
