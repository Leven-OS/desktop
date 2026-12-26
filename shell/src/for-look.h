// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QTimer>
class Settings;

// Stores the user's wallpaper and colors where the login screen can read them
class ForLook : public QObject
{
    Q_OBJECT
public:
    explicit ForLook(Settings *n, QObject *parent = nullptr);
private:
    void save();
    Settings *m_n;
    QTimer m_waitTimer;
    bool m_working = false;
};
