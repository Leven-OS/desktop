// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDBusContext>
#include <QDBusVariant>
#include <QObject>
#include <QVariantMap>
class Settings;
class ProgramQuestions;
class Picture;

using SettingsGroups = QMap<QString, QVariantMap>;

// Look for Flathub and GNOME apps via xdg-desktop-portal: theme, color, buttons, font
class Portal : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.Settings")
    Q_PROPERTY(uint version READ version CONSTANT)
public:
    explicit Portal(const Settings &settings, ProgramQuestions &questions, Picture &image, QObject *parent = nullptr);
    uint version() const { return 1; }
    void restore();
public Q_SLOTS:
    Q_SCRIPTABLE QDBusVariant Read(const QString &group, const QString &key);
    Q_SCRIPTABLE SettingsGroups ReadAll(const QStringList &groups);
Q_SIGNALS:
    Q_SCRIPTABLE void SettingChanged(const QString &group, const QString &key, const QDBusVariant &value);
private:
    const Settings &m_settings;
    SettingsGroups m_values;
};
