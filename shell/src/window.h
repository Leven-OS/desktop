// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QQuickWindow>

// Places our windows in layers above the desktop (KWin, wlr-layer-shell)
class Frame : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString is_active READ is_active NOTIFY activeChanged)
public:
    enum Kind { Wallpaper, Panel, Menu, OverlayLayer, Quick, ToolRow, Notification, AbovePanel, Chars, Island, Response };
    Q_ENUM(Kind)
    using QObject::QObject;
    Q_INVOKABLE void enqueue(QQuickWindow *window, Frame::Kind kind, int takesSpace = 0);
    QString is_active() const { return m_isActive; }
    Q_INVOKABLE void onActivation(QQuickWindow *window);
    // Names the screen for what opens next, empty asks KWin
    Q_INVOKABLE void aim(const QString &screen) { m_aim = screen; }
    // Space the window reserves and its edge margins, changeable at runtime
    Q_INVOKABLE void size(QQuickWindow *window, int takesSpace, int fromBottom = 0, int fromLeft = 0, int fromRight = 0);
    // Takes keyboard only when opened by the user
    Q_INVOKABLE void keyboard(QQuickWindow *window, bool yes);
    // Clickable region, clicks elsewhere pass through
    Q_INVOKABLE void clicking(QQuickWindow *window, const QRectF &area) { window->setMask(QRegion(area.toAlignedRect())); window->requestUpdate(); }
Q_SIGNALS:
    void activeChanged();
private:
    QString m_isActive, m_aim;
};
