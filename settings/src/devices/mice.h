// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "bus.h"
#include <QObject>

// Mice and touchpads; KWin applies and remembers changes
class Mice : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loaded MEMBER m_loaded NOTIFY changed)
    // Properties of the first device of that type, empty = none
    Q_PROPERTY(QVariantMap mouse READ mouse NOTIFY changed)
    Q_PROPERTY(QVariantMap touchpad READ touchpad NOTIFY changed)
    Q_PROPERTY(bool hasTablet MEMBER m_hasTablet NOTIFY changed)
    Q_PROPERTY(bool hasTouchscreen MEMBER m_hasTouchscreen NOTIFY changed)
    Q_PROPERTY(bool middleClickPaste READ middleClickPaste WRITE setMiddleClickPaste NOTIFY changed)
    Q_PROPERTY(int doubleClickInterval READ doubleClickInterval WRITE setDoubleClickInterval NOTIFY changed)
    Q_PROPERTY(bool singleClick READ singleClick WRITE setSingleClick NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit Mice(QObject *parent = nullptr);
    QVariantMap mouse() const { return first(false); }
    QVariantMap touchpad() const { return first(true); }
    bool middleClickPaste() const { return m_middleClickPaste; }
    void setMiddleClickPaste(bool yes);
    int doubleClickInterval() const { return m_doubleClickInterval; }
    void setDoubleClickInterval(int ms);
    bool singleClick() const { return m_singleClick; }
    void setSingleClick(bool yes);
    Q_INVOKABLE void apply(bool touchpad, const QString &propertyValue, const QVariant &value);
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void load();
private:
    QVariantMap first(bool touchpad) const;
    QMap<QString, QVariantMap> m_devices;
    QString m_error;
    int m_roundNumber = 0;
    bool m_loaded = false;
    bool m_hasTablet = false;
    bool m_hasTouchscreen = false;
    bool m_middleClickPaste = true;
    int m_doubleClickInterval = 400;
    bool m_singleClick = false;
};
