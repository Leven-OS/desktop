// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <KService>
#include <QObject>
#include <QVariantList>

// What opens what; choices are kept in mimeapps.list, shared by all Linux apps
class Defaults : public QObject
{
    Q_OBJECT
    // id, label, app (id), appTitle, icon, menu [{id, label, icon}]
    Q_PROPERTY(QVariantList kinds MEMBER m_kinds NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit Defaults(QObject *parent = nullptr);
    Q_INVOKABLE void apply(const QString &kind, const QString &app);
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private:
    void build();
    static KService::List menu(const QString &kind);
    static KService::Ptr picked(const QString &kind);
    QVariantList m_kinds;
    QString m_error;
};
