// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDBusConnection>
#include <QDBusVariant>
#include <QObject>
#include <QQmlParserStatus>
#include <QVariant>

// One system service value (Wi-Fi on, battery state): watches changes and can set it
class PropertyValue : public QObject, public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    Q_PROPERTY(QString service MEMBER m_service)
    Q_PROPERTY(QString path MEMBER m_path)
    Q_PROPERTY(QString iface MEMBER m_iface)
    Q_PROPERTY(QString name MEMBER m_name)
    // Another value of the service saying whether the device exists
    Q_PROPERTY(QString onlyWhen MEMBER m_onlyWhen)
    Q_PROPERTY(bool isAvailable READ isAvailable NOTIFY changed)
    Q_PROPERTY(QVariant value READ value NOTIFY changed)
public:
    explicit PropertyValue(QObject *parent = nullptr, const QDBusConnection &bus = QDBusConnection::systemBus());
    void classBegin() override {}
    void componentComplete() override;
    bool isAvailable() const { return m_value.isValid() && m_condition; }
    QVariant value() const { return m_value; }
    Q_INVOKABLE void apply(const QVariant &value);
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void change(const QString &iface, const QVariantMap &values, const QStringList &invalidated);
    void load();
private:
    void receive(const QVariantMap &values);
    QDBusConnection m_bus;
    QString m_service, m_path, m_iface, m_name, m_onlyWhen;
    QVariant m_value;
    bool m_condition = true;
};
