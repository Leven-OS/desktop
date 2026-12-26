// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QVariantList>

// Sessions from /usr/share/wayland-sessions and the chosen screen look
class Environment : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList list READ list CONSTANT)
    Q_PROPERTY(QString pickedOnes MEMBER m_pickedOnes NOTIFY changed)
    // id, arrangement (centered, household); custom looks also have background_mode and darkening
    Q_PROPERTY(QVariantMap look READ look CONSTANT)
public:
    explicit Environment(QObject *parent = nullptr);
    QVariantList list() const { return m_list; }
    QVariantMap look() const { return m_look; }
    Q_INVOKABLE QStringList command() const;
    Q_INVOKABLE QStringList variables() const;
    Q_INVOKABLE void remember() const;
Q_SIGNALS:
    void changed();
private:
    QVariantMap chosen() const;
    QVariantList m_list;
    QVariantMap m_look;
    QString m_pickedOnes;
};
