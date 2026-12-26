// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QVariantList>

// Human names and icons for app ids that send notifications
class Notifiers : public QObject
{
    Q_OBJECT
public:
    explicit Notifiers(QObject *parent = nullptr) : QObject(parent) {}
    // id, label, icon, alphabetical; skips uninstalled and hidden apps
    Q_INVOKABLE static QVariantList description(const QStringList &ids);
};
