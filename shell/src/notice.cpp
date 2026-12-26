// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "notice.h"
#include <QDBusConnection>
#include <QGuiApplication>

using namespace Qt::StringLiterals;

Notice::Notice(QObject *parent) : QObject(parent)
{
    auto bus = QDBusConnection::sessionBus();
    bus.registerObject(u"/org/kde/osdService"_s, this, QDBusConnection::ExportScriptableSlots);
    // If Plasma runs alongside, the address is its own
    bus.registerService(u"org.kde.plasmashell"_s);
}

void Notice::screenBrightnessChanged(int percent, const QString &, const QString &label, int, const QRect &)
{
    brightness(percent, QGuiApplication::screens().size() > 1 ? label : QString());
}

void Notice::volumeChanged(int percent, int most)
{
    Q_EMIT reveal(percent <= 0 ? u"soundOff"_s : percent < 50 ? u"quieterSound"_s : u"sound"_s, {}, percent, most);
}

void Notice::microphoneVolumeChanged(int percent)
{
    Q_EMIT reveal(percent <= 0 ? u"noMicrophone"_s : u"microphone"_s, {}, percent, 100);
}

void Notice::mediaPlayerVolumeChanged(int percent, const QString &player, const QString &)
{
    Q_EMIT reveal(u"music"_s, player, percent, 100);
}

void Notice::touchpadEnabledChanged(bool turnedOn)
{
    Q_EMIT reveal(u"mouse"_s, turnedOn ? tr("Touchpad on") : tr("Touchpad off"), -1, 0);
}

void Notice::wifiEnabledChanged(bool isOn)
{
    Q_EMIT reveal(isOn ? u"wifi"_s : u"wifiOff"_s, isOn ? tr("Wi-Fi on") : tr("Wi-Fi off"), -1, 0);
}

void Notice::bluetoothEnabledChanged(bool turnedOn)
{
    Q_EMIT reveal(u"bluetooth"_s, turnedOn ? tr("Bluetooth on") : tr("Bluetooth off"), -1, 0);
}

void Notice::powerProfileChanged(const QString &mode)
{
    Q_EMIT reveal(u"battery"_s, mode == u"power-saver" ? tr("Power saving") : mode == u"performance" ? tr("Full performance") : tr("Balanced performance"), -1, 0);
}

void Notice::showText(const QString &icon, const QString &text)
{
    const QString character = icon.contains(u"head") ? u"headphones"_s : icon.contains(u"microphone") ? u"microphone"_s : icon.contains(u"audio") ? u"speaker"_s : u"info"_s;
    Q_EMIT reveal(character, text, -1, 0);
}
