// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QStringList>
#include <QUrl>

// What can be brought over from Linux Mint; Cinnamon settings are only read
class Cinnamon : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool found READ found NOTIFY changed)
    Q_PROPERTY(QUrl wallpaper MEMBER m_wallpaper NOTIFY changed)
    Q_PROPERTY(QStringList panel MEMBER m_panel NOTIFY changed)
    Q_PROPERTY(QStringList menu MEMBER m_menu NOTIFY changed)
    Q_PROPERTY(QStringList names READ names NOTIFY changed)
public:
    explicit Cinnamon(QObject *parent = nullptr);
    bool found() const { return !m_wallpaper.isEmpty() || !m_panel.isEmpty() || !m_menu.isEmpty(); }
    QStringList names() const;
Q_SIGNALS:
    void changed();
private:
    void load(const QString &listing);
    QUrl m_wallpaper;
    QStringList m_panel, m_menu;
};
