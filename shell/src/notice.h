// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QRect>

// Key feedback (volume, brightness, layout) that KDE services send to Plasma's address
class Notice : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.osdService")
public:
    explicit Notice(QObject *parent = nullptr);
public Q_SLOTS:
    Q_SCRIPTABLE void brightnessChanged(int percent) { brightness(percent, {}); }
    Q_SCRIPTABLE void screenBrightnessChanged(int percent, const QString &id, const QString &label, int order, const QRect &screen);
    Q_SCRIPTABLE void keyboardBrightnessChanged(int percent) { Q_EMIT reveal(QStringLiteral("keyboard"), {}, percent, 100); }
    Q_SCRIPTABLE void volumeChanged(int percent) { volumeChanged(percent, 100); }
    Q_SCRIPTABLE void volumeChanged(int percent, int most);
    Q_SCRIPTABLE void microphoneVolumeChanged(int percent);
    Q_SCRIPTABLE void mediaPlayerVolumeChanged(int percent, const QString &player, const QString &icon);
    Q_SCRIPTABLE void kbdLayoutChanged(const QString &arrangement) { Q_EMIT reveal(QStringLiteral("keyboard"), arrangement, -1, 0); }
    Q_SCRIPTABLE void touchpadEnabledChanged(bool turnedOn);
    Q_SCRIPTABLE void wifiEnabledChanged(bool isOn);
    Q_SCRIPTABLE void bluetoothEnabledChanged(bool turnedOn);
    Q_SCRIPTABLE void powerProfileChanged(const QString &mode);
    Q_SCRIPTABLE void showText(const QString &icon, const QString &text);
Q_SIGNALS:
    // hodnota -1: text only
    void reveal(const QString &character, const QString &text, int value, int most);
private:
    void brightness(int percent, const QString &label) { Q_EMIT reveal(QStringLiteral("sun"), label, percent, 100); }
};
