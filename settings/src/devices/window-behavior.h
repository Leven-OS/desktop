// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QVariantMap>

// Window focus, titlebar clicks, Super+drag and Alt+Tab scope in kwinrc
class WindowBehavior : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap options MEMBER m_options NOTIFY changed)
    Q_PROPERTY(int changedCount READ changedCount NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit WindowBehavior(QObject *parent = nullptr);
    int changedCount() const;
    Q_INVOKABLE void apply(const QString &key, const QVariant &value);
    Q_INVOKABLE void restore();
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private:
    void load();
    void reconfigure();
    QVariantMap m_options;
    QString m_error;
};
