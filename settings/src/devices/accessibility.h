// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QVariantMap>

// Accessibility: writes the option and tells KWin, which does the work
class Accessibility : public QObject
{
    Q_OBJECT
    // Keys as in accessibility.cpp, plus "filterMode" (-1 = off) and "indicator" (cursor size in px)
    Q_PROPERTY(QVariantMap options MEMBER m_options NOTIFY changed)
    // The screen reader is a separate program, without it the switch does nothing
    Q_PROPERTY(bool hasScreenReader MEMBER m_hasScreenReader CONSTANT)
public:
    explicit Accessibility(QObject *parent = nullptr);
    Q_INVOKABLE void apply(const QString &key, const QVariant &value);
    // 1 zooms in, -1 out, 0 resets
    Q_INVOKABLE void magnifier(int direction);
Q_SIGNALS:
    void changed();
private:
    QVariantMap m_options;
    bool m_hasScreenReader = false;
};
