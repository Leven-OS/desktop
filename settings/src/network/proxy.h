// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QVariantMap>

// Proxy, written to kioslaverc (browsers, Plasma) and environment.d (other programs)
class Proxy : public QObject
{
    Q_OBJECT
    // none, manual, script
    Q_PROPERTY(QString kind READ kind NOTIFY changed)
    // address, port, exceptions, script
    Q_PROPERTY(QVariantMap details READ details NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit Proxy(QObject *parent = nullptr);
    QString kind() const { return m_kind; }
    QVariantMap details() const { return m_details; }
    Q_INVOKABLE static QVariantMap checkNow(const QString &kind, const QVariantMap &details);
    Q_INVOKABLE void save(const QString &kind, const QVariantMap &details);
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
    static QString variablesFile();
Q_SIGNALS:
    void changed();
private:
    void load();
    bool writeVariables() const;
    QString m_kind, m_error;
    QVariantMap m_details;
};
