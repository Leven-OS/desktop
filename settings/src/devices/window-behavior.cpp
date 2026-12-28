// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "window-behavior.h"
#include <KConfigGroup>
#include <KSharedConfig>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>

using namespace Qt::StringLiterals;

static KSharedConfig::Ptr kwinFile() { return KSharedConfig::openConfig(u"kwinrc"_s, KConfig::NoGlobals); }

WindowBehavior::WindowBehavior(QObject *parent) : QObject(parent)
{
    load();
}

void WindowBehavior::load()
{
    auto cfg = kwinFile();
    cfg->reparseConfiguration();
    const auto win = cfg->group(u"Windows"_s);
    const auto mouse = cfg->group(u"MouseBindings"_s);
    const auto tab = cfg->group(u"TabBox"_s);

    m_options[u"focusPolicy"_s] = win.readEntry("FocusPolicy", u"ClickToFocus"_s);
    m_options[u"autoRaise"_s] = win.readEntry("AutoRaise", false);
    m_options[u"doubleClick"_s] = win.readEntry("TitlebarDoubleClickCommand", u"Maximize"_s);
    m_options[u"middleClick"_s] = mouse.readEntry("CommandActiveTitlebar2", u"Lower"_s);
    m_options[u"superDrag"_s] = mouse.readEntry("CommandAll1", u"Move"_s) == u"Move"_s;
    const int desk = tab.readEntry("DesktopMode", 1);
    const int scr = tab.readEntry("MultiScreenMode", 0);
    // "all" (all desktops & screens), "desktop" (current desktop), "screen" (current screen)
    m_options[u"altTabScope"_s] = scr == 1 ? u"screen"_s : desk == 0 ? u"desktop"_s : u"all"_s;
    Q_EMIT changed();
}

int WindowBehavior::changedCount() const
{
    int n = 0;
    if (m_options.value(u"focusPolicy"_s).toString() != u"ClickToFocus"_s) n++;
    if (m_options.value(u"autoRaise"_s).toBool()) n++;
    if (m_options.value(u"doubleClick"_s).toString() != u"Maximize"_s) n++;
    if (m_options.value(u"middleClick"_s).toString() != u"Lower"_s) n++;
    if (!m_options.value(u"superDrag"_s).toBool()) n++;
    if (m_options.value(u"altTabScope"_s).toString() != u"all"_s) n++;
    return n;
}

void WindowBehavior::reconfigure()
{
    QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/KWin"_s, u"org.kde.KWin"_s, u"reconfigure"_s));
}

void WindowBehavior::apply(const QString &key, const QVariant &value)
{
    if (m_options.value(key) == value)
        return;
    auto cfg = kwinFile();
    auto win = cfg->group(u"Windows"_s);
    auto mouse = cfg->group(u"MouseBindings"_s);
    auto tab = cfg->group(u"TabBox"_s);

    if (key == u"focusPolicy"_s) {
        win.writeEntry("FocusPolicy", value.toString());
    } else if (key == u"autoRaise"_s) {
        win.writeEntry("AutoRaise", value.toBool());
    } else if (key == u"doubleClick"_s) {
        win.writeEntry("TitlebarDoubleClickCommand", value.toString());
    } else if (key == u"middleClick"_s) {
        mouse.writeEntry("CommandActiveTitlebar2", value.toString());
        mouse.writeEntry("CommandInactiveTitlebar2", value.toString());
    } else if (key == u"superDrag"_s) {
        mouse.writeEntry("CommandAllKey", u"Meta"_s);
        mouse.writeEntry("CommandAll1", value.toBool() ? u"Move"_s : u"Nothing"_s);
    } else if (key == u"altTabScope"_s) {
        const QString s = value.toString();
        tab.writeEntry("DesktopMode", s == u"desktop"_s ? 0 : 1);
        tab.writeEntry("MultiScreenMode", s == u"screen"_s ? 1 : 0);
    } else {
        return;
    }

    if (!cfg->sync()) {
        m_error = tr("The change couldn't be saved. The disk may be full.");
        Q_EMIT changed();
        return;
    }
    m_error.clear();
    load();
    reconfigure();
}

void WindowBehavior::restore()
{
    auto cfg = kwinFile();
    auto win = cfg->group(u"Windows"_s);
    auto mouse = cfg->group(u"MouseBindings"_s);
    auto tab = cfg->group(u"TabBox"_s);
    win.writeEntry("FocusPolicy", u"ClickToFocus"_s);
    win.writeEntry("AutoRaise", false);
    win.writeEntry("TitlebarDoubleClickCommand", u"Maximize"_s);
    mouse.writeEntry("CommandActiveTitlebar2", u"Lower"_s);
    mouse.writeEntry("CommandInactiveTitlebar2", u"Lower"_s);
    mouse.writeEntry("CommandAllKey", u"Meta"_s);
    mouse.writeEntry("CommandAll1", u"Move"_s);
    tab.writeEntry("DesktopMode", 1);
    tab.writeEntry("MultiScreenMode", 0);
    if (!cfg->sync())
        m_error = tr("The change couldn't be saved. The disk may be full.");
    load();
    reconfigure();
}
