// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "window.h"
#include "request.h"
#include <LayerShellQt/Window>
#include <QQmlComponent>
#include <QQuickWindow>

using LS = LayerShellQt::Window;
using namespace Qt::StringLiterals;

QQuickWindow *revealRequest(QQmlEngine &machine, Request &request)
{
    QQmlComponent c(&machine, u"Verification"_s, u"Secret"_s);
    auto *window = qobject_cast<QQuickWindow *>(c.createWithInitialProperties({{u"request"_s, QVariant::fromValue(&request)}}));
    if (!window) {
        qWarning() << c.errors();
        return nullptr;
    }
    auto *v = LS::get(window);
    v->setScope(u"menu"_s);
    v->setLayer(LS::LayerOverlay);
    v->setAnchors(LS::Anchors(LS::AnchorTop) | LS::AnchorBottom | LS::AnchorLeft | LS::AnchorRight);
    v->setExclusiveZone(-1);
    v->setKeyboardInteractivity(LS::KeyboardInteractivityExclusive);
    window->show();
    return window;
}
