// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "bus.h"
#include <QObject>
#include <QStringList>

// Screen off and sleep: PowerDevil via powerdevilrc, battery from UPower
class Power : public QObject
{
    Q_OBJECT
    // Without PowerDevil changes would do nothing
    Q_PROPERTY(bool is_running MEMBER m_isRunning NOTIFY changed)
    Q_PROPERTY(bool loaded MEMBER m_loaded NOTIFY changed)
    Q_PROPERTY(bool canSuspend MEMBER m_canSuspend NOTIFY changed)
    Q_PROPERTY(bool hasBattery READ hasBattery NOTIFY changed)
    Q_PROPERTY(int battery READ battery NOTIFY changed)
    // "Charging, full in 1 h 20 min"
    Q_PROPERTY(QString batteryStatus READ batteryStatus NOTIFY changed)
    Q_PROPERTY(bool hasLid MEMBER m_hasLid NOTIFY changed)
    Q_PROPERTY(bool hasChargeLimit MEMBER m_hasChargeLimit NOTIFY changed)
    Q_PROPERTY(int chargeLimit MEMBER m_chargeLimit NOTIFY changed)
    Q_PROPERTY(bool hasKeyboardBacklight MEMBER m_hasKeyboardBacklight NOTIFY changed)
    Q_PROPERTY(int keyboardBacklight MEMBER m_keyboardBacklight NOTIFY changed)
    // power-saver, balanced, performance; empty = not supported
    Q_PROPERTY(QStringList performanceLevels MEMBER m_performanceLevels NOTIFY changed)
    Q_PROPERTY(QString performance MEMBER m_performance NOTIFY changed)
    // AC/Battery screen and suspend in seconds (0 = never), lid and button as in PowerDevil
    Q_PROPERTY(QVariantMap options MEMBER m_options NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    enum Activity { Nothing = 0, Suspend = 1, TurnOff = 8, Ask = 16, Lock = 32, Dim = 64 };
    Q_ENUM(Activity)
    explicit Power(QObject *parent = nullptr);
    bool hasBattery() const { return m_battery.value(QStringLiteral("IsPresent")).toBool() && m_battery.value(QStringLiteral("Type")).toUInt() == 2; }
    int battery() const { return qRound(m_battery.value(QStringLiteral("Percentage")).toDouble()); }
    QString batteryStatus() const;
    Q_INVOKABLE void apply(const QString &option, int value);
    Q_INVOKABLE void setChargeLimit(int percent);
    Q_INVOKABLE void setKeyboardBacklight(int percent);
    Q_INVOKABLE void setPerformance(const QString &performance);
    Q_INVOKABLE static QString duration(int seconds);
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void loadBattery();
    void loadPerformance();
private:
    void loadOptions();
    void loadChargeLimit();
    void loadKeyboardBacklight();
    QVariantMap m_battery, m_options;
    QStringList m_performanceLevels;
    QString m_performance, m_error, m_chargeLimitPath;
    int m_chargeLimit = 100, m_keyboardBacklight = 0, m_keyboardBacklightMax = 0;
    bool m_isRunning = false, m_loaded = false, m_canSuspend = true, m_hasLid = false, m_hasChargeLimit = false, m_hasKeyboardBacklight = false;
};
