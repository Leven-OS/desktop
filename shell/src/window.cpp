// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "window.h"
#include <QDBusInterface>
#include <QDBusReply>
#include <QGuiApplication>
#include <QScreen>
#include <QTimer>
#include <LayerShellQt/Window>

using LS = LayerShellQt::Window;

void Frame::enqueue(QQuickWindow *window, Kind kind, int takesSpace)
{
    auto *v = LS::get(window);
    LS::Anchors anchorsList;
    switch (kind) {
    case Wallpaper:
        // KWin recognizes the desktop by the name „desktop“, else the overview lacks the wallpaper
        v->setScope(QStringLiteral("desktop"));
        v->setLayer(LS::LayerBackground);
        anchorsList = LS::Anchors(LS::AnchorTop) | LS::AnchorBottom | LS::AnchorLeft | LS::AnchorRight;
        v->setExclusiveZone(-1);
        // No keyboard at show, or KWin gives it to the wallpaper after a shell restart
        v->setKeyboardInteractivity(LS::KeyboardInteractivityNone);
        QTimer::singleShot(1000, window, [window, v] {
            v->setKeyboardInteractivity(LS::KeyboardInteractivityOnDemand);
            window->requestUpdate();
        });
        break;
    case Panel:
        v->setScope(QStringLiteral("dock"));
        v->setLayer(LS::LayerTop);
        anchorsList = LS::Anchors(LS::AnchorBottom) | LS::AnchorLeft | LS::AnchorRight;
        v->setExclusiveZone(takesSpace);
        v->setKeyboardInteractivity(LS::KeyboardInteractivityNone);
        break;
    case Menu:
        v->setScope(QStringLiteral("menu"));
        v->setLayer(LS::LayerTop);
        anchorsList = LS::Anchors(LS::AnchorBottom) | LS::AnchorLeft;
        v->setExclusiveZone(-1);
        v->setKeyboardInteractivity(LS::KeyboardInteractivityOnDemand);
        break;
    case Quick:
        v->setScope(QStringLiteral("quick"));
        v->setLayer(LS::LayerTop);
        anchorsList = LS::Anchors(LS::AnchorBottom) | LS::AnchorRight;
        v->setExclusiveZone(-1);
        v->setKeyboardInteractivity(LS::KeyboardInteractivityOnDemand);
        break;
    case Notification:
        v->setScope(QStringLiteral("notification"));
        v->setLayer(LS::LayerOverlay);
        anchorsList = LS::Anchors(LS::AnchorBottom) | LS::AnchorRight;
        v->setExclusiveZone(-1);
        v->setKeyboardInteractivity(LS::KeyboardInteractivityNone);
        break;
    case AbovePanel:
        v->setScope(QStringLiteral("abovePanel"));
        v->setLayer(LS::LayerOverlay);
        anchorsList = LS::Anchors(LS::AnchorBottom) | LS::AnchorLeft;
        v->setExclusiveZone(-1);
        v->setKeyboardInteractivity(LS::KeyboardInteractivityNone);
        break;
    case Chars:
        v->setScope(QStringLiteral("chars"));
        v->setLayer(LS::LayerTop);
        anchorsList = LS::AnchorBottom;
        v->setExclusiveZone(-1);
        v->setKeyboardInteractivity(LS::KeyboardInteractivityOnDemand);
        break;
    case ToolRow:
        v->setScope(QStringLiteral("toolRow"));
        v->setLayer(LS::LayerOverlay);
        anchorsList = LS::AnchorTop;
        v->setExclusiveZone(-1);
        v->setKeyboardInteractivity(LS::KeyboardInteractivityNone);
        break;
    case Island:
        v->setScope(QStringLiteral("island"));
        v->setLayer(LS::LayerOverlay);
        anchorsList = LS::AnchorTop;
        v->setExclusiveZone(-1);
        v->setKeyboardInteractivity(LS::KeyboardInteractivityNone);
        break;
    case Response:
        v->setScope(QStringLiteral("response"));
        v->setLayer(LS::LayerOverlay);
        anchorsList = LS::AnchorBottom;
        v->setExclusiveZone(0);
        v->setKeyboardInteractivity(LS::KeyboardInteractivityNone);
        break;
    case OverlayLayer:
        // Full screen so a click anywhere outside closes the menu
        v->setScope(QStringLiteral("menu"));
        v->setLayer(LS::LayerOverlay);
        anchorsList = LS::Anchors(LS::AnchorTop) | LS::AnchorBottom | LS::AnchorLeft | LS::AnchorRight;
        v->setExclusiveZone(-1);
        v->setKeyboardInteractivity(LS::KeyboardInteractivityExclusive);
        break;
    }
    v->setAnchors(anchorsList);
    // Qt moves a new window to the screen matching its position, so set the position
    window->setPosition(window->screen()->geometry().topLeft());
    v->setScreen(window->screen());
    // Panel and wallpaper are destroyed with their monitor, never moved to another
    if (kind != Panel && kind != Wallpaper)
        connect(window, &QWindow::screenChanged, v, [window, v](QScreen *s) {
            if (s && !window->handle())
                window->setPosition(s->geometry().topLeft());
            v->setScreen(s);
        });
}

void Frame::onActivation(QQuickWindow *window)
{
    const auto screens = QGuiApplication::screens();
    if (screens.size() < 2)
        return;
    auto query = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"), QStringLiteral("/KWin"), QStringLiteral("org.kde.KWin"), QStringLiteral("activeOutputName"));
    // Opening must not wait, rather show at the last place
    const QString name = m_aim.isEmpty() ? QDBusReply<QString>(QDBusConnection::sessionBus().call(query, QDBus::Block, 100)).value() : m_aim;
    if (name.isEmpty())
        return;
    for (auto *s : screens)
        if (s->name() == name)
            window->setScreen(s);
    if (std::exchange(m_isActive, name) != m_isActive)
        Q_EMIT activeChanged();
}

void Frame::keyboard(QQuickWindow *window, bool yes)
{
    LS::get(window)->setKeyboardInteractivity(yes ? LS::KeyboardInteractivityOnDemand : LS::KeyboardInteractivityNone);
    window->requestUpdate();
}

void Frame::size(QQuickWindow *window, int takesSpace, int fromBottom, int fromLeft, int fromRight)
{
    auto *v = LS::get(window);
    v->setExclusiveZone(takesSpace);
    v->setMargins(QMargins(fromLeft, 0, fromRight, fromBottom));
    // Without another frame the change shows only at the next repaint
    window->requestUpdate();
}
