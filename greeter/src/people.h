// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QVariantList>

// People who can log in, last logged in first
class People : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList list READ list CONSTANT)
    // Selected user's look: tint, font, contrast, reduceMotion, background_mode
    Q_PROPERTY(QVariantMap design MEMBER m_design NOTIFY designChanged)
public:
    explicit People(QObject *parent = nullptr);
    QVariantList list() const { return m_list; }
    Q_INVOKABLE void remember(const QString &id) const;
    Q_INVOKABLE void showDesign(const QString &id);
Q_SIGNALS:
    void designChanged();
private:
    QVariantMap m_design;
    QVariantList m_list;
};
