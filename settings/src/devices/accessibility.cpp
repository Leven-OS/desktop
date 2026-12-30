// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "accessibility.h"
#include "bus.h"
#include <KConfigGroup>
#include <KSharedConfig>
#include <QDir>
#include <QFile>
#include <QDBusPendingCall>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

// Keys verified in KWin 6.6; KWin watches kaccessrc, a notified write is enough
struct Switcher { QString name, group, key; };
static const Switcher Toggles[] = {
    {u"stickyKeys"_s, u"Keyboard"_s, u"StickyKeys"_s},
    {u"slowKeys"_s, u"Keyboard"_s, u"SlowKeys"_s},
    {u"bounceKeys"_s, u"Keyboard"_s, u"BounceKeys"_s},
    {u"mouseKeys"_s, u"Mouse"_s, u"MouseKeys"_s},
    {u"imageReader"_s, u"ScreenReader"_s, u"Enabled"_s},
    {u"visualBell"_s, u"Bell"_s, u"VisibleBell"_s},
};
static const QString FilterMode = u"colorblindnesscorrection"_s, Find = u"shakecursor"_s;

static KSharedConfig::Ptr file(const QString &name) { return KSharedConfig::openConfig(name, KConfig::NoGlobals); }

static void effect(QObject *who, const QString &method_name, const QString &name, const Bus::Answer &done = {})
{
    Bus::call(who, {u"org.kde.KWin"_s, u"/Effects"_s, u"org.kde.kwin.Effects"_s}, method_name, {name}, done, QDBusConnection::sessionBus());
}

Accessibility::Accessibility(QObject *parent) : QObject(parent), m_hasScreenReader(!QStandardPaths::findExecutable(u"orca"_s).isEmpty())
{
    for (const auto &p : Toggles)
        m_options[p.name] = file(u"kaccessrc"_s)->group(p.group).readEntry(p.key, false);
    const auto kwin = file(u"kwinrc"_s);
    const KConfigGroup effects = kwin->group(u"Plugins"_s);
    m_options[u"filterMode"_s] = effects.readEntry(FilterMode + u"Enabled"_s, false) ? kwin->group(u"Effect-"_s + FilterMode).readEntry("Mode", 0) : -1;
    m_options[u"find"_s] = effects.readEntry(Find + u"Enabled"_s, true);
    m_options[u"indicator"_s] = file(u"kcminputrc"_s)->group(u"Mouse"_s).readEntry("cursorSize", 24);
    const auto audio = file(u"kaccessrc"_s)->group(u"Audio"_s);
    m_options[u"monoAudio"_s] = audio.readEntry("MonoAudio", false);
    m_options[u"audioBalance"_s] = audio.readEntry("Balance", 0);
    m_options[u"virtualKeyboard"_s] = !kwin->group(u"Wayland"_s).readEntry("InputMethod", QString()).isEmpty();
}

static void applyMonoConfig(bool on)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + u"/pipewire/pipewire.conf.d"_s;
    const QString path = dir + u"/99-leven-mono.conf"_s;
    if (!on) {
        QFile::remove(path);
        return;
    }
    QDir().mkpath(dir);
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write("context.modules = [\n"
                "  { name = libpipewire-module-loopback\n"
                "    args = {\n"
                "      node.description = \"Mono\"\n"
                "      capture.props = { node.name = \"leven_mono_in\" media.class = Audio/Sink audio.position = [ MONO ] }\n"
                "      playback.props = { node.name = \"leven_mono_out\" audio.position = [ FL FR ] }\n"
                "    }\n"
                "  }\n"
                "]\n");
    }
}

void Accessibility::apply(const QString &key, const QVariant &value)
{
    if (m_options.value(key) == value)
        return;
    m_options[key] = value;
    Q_EMIT changed();
    if (key == u"monoAudio"_s || key == u"audioBalance"_s) {
        auto s = file(u"kaccessrc"_s);
        if (key == u"monoAudio"_s) {
            s->group(u"Audio"_s).writeEntry("MonoAudio", value.toBool(), KConfig::Notify);
            applyMonoConfig(value.toBool());
        } else {
            s->group(u"Audio"_s).writeEntry("Balance", qBound(-100, value.toInt(), 100), KConfig::Notify);
        }
        s->sync();
        return;
    }
    if (key == u"virtualKeyboard"_s) {
        auto s = file(u"kwinrc"_s);
        const QString desk = QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"applications/com.github.maliit.keyboard.desktop"_s);
        s->group(u"Wayland"_s).writeEntry("InputMethod", value.toBool() ? (desk.isEmpty() ? u"/usr/share/applications/com.github.maliit.keyboard.desktop"_s : desk) : QString());
        s->sync();
        QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/KWin"_s, u"org.kde.KWin"_s, u"reconfigure"_s));
        return;
    }
    if (key == u"indicator"_s) {
        auto s = file(u"kcminputrc"_s);
        s->group(u"Mouse"_s).writeEntry("cursorSize", value.toInt());
        s->sync();
        // 5 = cursor changed
        auto m = QDBusMessage::createSignal(u"/KGlobalSettings"_s, u"org.kde.KGlobalSettings"_s, u"notifyChange"_s);
        m.setArguments({5, 0});
        QDBusConnection::sessionBus().send(m);
        return;
    }
    if (key == u"filterMode"_s || key == u"find"_s) {
        const bool filterMode = key == u"filterMode"_s, yes = filterMode ? value.toInt() >= 0 : value.toBool();
        const QString name = filterMode ? FilterMode : Find;
        auto s = file(u"kwinrc"_s);
        s->group(u"Plugins"_s).writeEntry(name + u"Enabled"_s, yes);
        if (filterMode && yes)
            s->group(u"Effect-"_s + FilterMode).writeEntry("Mode", value.toInt());
        s->sync();
        if (!yes)
            return effect(this, u"unloadEffect"_s, name);
        // A loaded filter keeps the old type in memory, reload it
        return effect(this, u"loadEffect"_s, name, [this, name](const QDBusMessage &) { effect(this, u"reconfigureEffect"_s, name); });
    }
    for (const auto &p : Toggles)
        if (p.name == key) {
            auto s = file(u"kaccessrc"_s);
            s->group(p.group).writeEntry(p.key, value.toBool(), KConfig::Notify);
            s->sync();
        }
}

void Accessibility::magnifier(int direction)
{
    Bus::call(this, {u"org.kde.kglobalaccel"_s, u"/component/kwin"_s, u"org.kde.kglobalaccel.Component"_s}, u"invokeShortcut"_s,
                      {direction > 0 ? u"view_zoom_in"_s : direction < 0 ? u"view_zoom_out"_s : u"view_actual_size"_s}, {}, QDBusConnection::sessionBus());
}
