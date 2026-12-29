// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "decoration.h"
#include "colors.h"
#include "color-switcher.h"
#include "load-fonts.h"
#include "settings.h"
#include "shadow.h"
#include <algorithm>
#include <KDecoration3/DecoratedWindow>
#include <KPluginFactory>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QPainter>
#include <QPainterPath>
#include <QQmlEngine>

using namespace Qt::StringLiterals;
using namespace KDecoration3;

K_PLUGIN_FACTORY_WITH_JSON(DecorationFactory, "decoration.json", registerPlugin<WindowFrame>();)

WindowFrame::WindowFrame(QObject *parent, const QVariantList &args)
    : Decoration(parent, args)
{
    static std::weak_ptr<Settings> sharedReason;
    m_settings = sharedReason.lock();
    if (!m_settings)
        sharedReason = m_settings = std::make_shared<Settings>(Settings::path(), nullptr, true);
    static const int typ = qmlRegisterSingletonType<ColorSwitcher>("Environment.WindowFrame", 1, 0, "ColorSwitcher", [n = m_settings](QQmlEngine *, QJSEngine *) { return new ColorSwitcher(n, nullptr); });
    Q_UNUSED(typ)
}

bool WindowFrame::init()
{
    auto *w = window();
    m_closeAction = new WheelTurn(DecorationButtonType::Close, this);
    m_maximizeButton = new WheelTurn(DecorationButtonType::Maximize, this);
    m_minimizeButton = new WheelTurn(DecorationButtonType::Minimize, this);
    m_maximizeButton->setAcceptedButtons(Qt::LeftButton | Qt::RightButton);
    m_closeAction->setVisible(w->isCloseable());
    const auto smi = [this, w] {
        m_maximizeButton->setVisible(w->isResizeable() && w->isMaximizeable());
        m_minimizeButton->setVisible(w->isMinimizeable());
        arrange();
    };
    smi();
    // KDecoration attaches its own button actions, disconnect them or each fires twice
    for (auto *t : {m_closeAction, m_maximizeButton, m_minimizeButton})
        disconnect(t, &DecorationButton::clicked, this, nullptr);
    connect(m_closeAction, &DecorationButton::clicked, this, [this] { requestClose(); });
    connect(m_minimizeButton, &DecorationButton::clicked, this, [this] { requestMinimize(); });
    connect(m_maximizeButton, &DecorationButton::clicked, this, [this](Qt::MouseButton b) { b == Qt::RightButton ? tiling() : requestToggleMaximization(b); });
    connect(w, &DecoratedWindow::minimizeableChanged, this, smi);
    connect(w, &DecoratedWindow::resizeableChanged, this, smi);
    connect(w, &DecoratedWindow::maximizeableChanged, this, smi);
    connect(w, &DecoratedWindow::closeableChanged, m_closeAction, &DecorationButton::setVisible);
    connect(w, &DecoratedWindow::captionChanged, this, [this] { update(titleBar()); });
    connect(w, &DecoratedWindow::activeChanged, this, &WindowFrame::tvar);
    connect(w, &DecoratedWindow::sizeChanged, this, &WindowFrame::arrange);
    connect(w, &DecoratedWindow::maximizedChanged, this, &WindowFrame::tvar);
    connect(w, &DecoratedWindow::adjacentScreenEdgesChanged, this, &WindowFrame::tvar);
    connect(m_settings.get(), &Settings::changed, this, &WindowFrame::tvar);
    tvar();
    return true;
}

// Calendar and Files draw their own top row, see tokens.json
bool WindowFrame::ownHeader() const
{
    const QString name = window()->windowClass();
    return name.contains(QStringLiteral(PROJECT_ID)) && std::ranges::any_of(Colors::OwnHeader, [&](const char *o) { return name.endsWith(QLatin1String(o)); });
}

int WindowFrame::corner() const
{
    const auto *w = window();
    const bool atEdge = w->isMaximized() || w->isMaximizedVertically() || w->isMaximizedHorizontally() || w->adjacentScreenEdges() != Qt::Edges();
    return atEdge && !m_settings->spaces() ? 0 : m_settings->corners();
}

void WindowFrame::tvar()
{
    const auto &b = Colors::pack(m_settings->palette(), m_settings->dark(), m_settings->contrast());
    const bool maximized = window()->isMaximized();
    setBorders(QMarginsF(0, ownHeader() ? 0 : Colors::TitleBar, 0, 0));
    setBorderRadius(BorderRadius(corner()));
    // Thin border; KWin cannot draw it translucent, so premix the color with the surface
    const bool is_active = window()->isActive();
    const QColor h = QColor::fromRgba(b.margin), pl = QColor::fromRgb(b.topSurface);
    const qreal strength = std::min(1.0, h.alphaF() * (is_active ? 2.2 : 1.3));
    const auto blend = [&](int x, int y) { return qRound(y + (x - y) * strength); };
    setBorderOutline(maximized && !m_settings->spaces() ? BorderOutline() : BorderOutline(1, QColor(blend(h.red(), pl.red()), blend(h.green(), pl.green()), blend(h.blue(), pl.blue())), BorderRadius(corner())));
    setShadow(maximized ? nullptr : windowShadow(corner(), b.shadow, is_active));
    const qreal stroke = maximized ? 0 : 6;
    setResizeOnlyBorders(QMarginsF(stroke, stroke, stroke, stroke));
    arrange();
}

void WindowFrame::arrange()
{
    const qreal s = size().width(), v = borderTop();
    setTitleBar(QRectF(0, 0, s, v));
    m_closeAction->setGeometry(QRectF(s - 40, 0, 40, v));
    m_maximizeButton->setGeometry(QRectF(s - 72, 0, 32, v));
    m_minimizeButton->setGeometry(QRectF(s - (m_maximizeButton->isVisible() ? 104 : 72), 0, 32, v));
    if (m_settings->blurring() > 0 && v > 0) {
        QPainterPath path;
        path.addRoundedRect(QRectF(0, 0, s, v + 2 * corner()), corner(), corner());
        setBlurRegion(QRegion(path.toFillPolygon().toPolygon()) & QRegion(0, 0, int(s), int(v)));
    } else {
        setBlurRegion(QRegion());
    }
    update();
}

void WindowFrame::paint(QPainter *p, const QRectF &area)
{
    if (borderTop() <= 0)
        return;
    const auto *w = window();
    const auto &b = Colors::pack(m_settings->palette(), m_settings->dark(), m_settings->contrast());
    const int transparency = m_settings->transparency(), r = corner();
    const QRectF toolRow(0, 0, size().width(), borderTop());

    p->save();
    p->setClipRect(toolRow & area);
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(Qt::NoPen);
    const QRectF tvar = toolRow.adjusted(0, 0, 0, 2 * r);
    p->setBrush(Colors::translucency(b.topSurface, transparency));
    p->drawRoundedRect(tvar, r, r);
    int sidebar = 0;
    for (const auto &o : Colors::SideWindows)
        if (w->windowClass().endsWith(QLatin1String(o.className)) && w->windowClass().contains(QStringLiteral(PROJECT_ID)) && size().width() >= o.od)
            sidebar = o.breadth;
    const bool settings = w->windowClass().contains(QStringLiteral(PROJECT_ID ".settings"));
    if (sidebar > 0) {
        p->save();
        p->setClipRect(QRectF(0, 0, sidebar, toolRow.height()));
        p->setCompositionMode(QPainter::CompositionMode_Source);
        p->setBrush(w->isActive() ? Colors::translucency(b.sidebarSurface, transparency) : QColor::fromRgb(b.sidebar));
        p->drawRoundedRect(tvar, r, r);
        p->restore();
    }

    const QString household = QString::fromLatin1(fontSet(m_settings->textFont())->accentFamily);
    loadFont(household);
    QFont textFont(household);
    textFont.setPixelSize(14);
    textFont.setWeight(QFont::Weight(500));
    p->setFont(textFont);
    p->setPen(QColor::fromRgba(w->isActive() ? b.text : b.text2));
    const QRectF spot = sidebar > 0 ? QRectF(22, 0, sidebar - 32, toolRow.height()) : toolRow.adjusted(112, 0, -112, 0);
    if (!settings)
        p->drawText(spot, (sidebar > 0 ? Qt::AlignLeft | Qt::AlignVCenter : Qt::AlignCenter) | Qt::TextSingleLine, p->fontMetrics().elidedText(w->caption(), Qt::ElideRight, int(spot.width())));

    for (auto *k : {m_minimizeButton, m_maximizeButton, m_closeAction})
        if (k->isVisible() && k->geometry().intersects(area))
            k->paint(p, area);
    if (!w->isActive() && w->windowClass().contains(QStringLiteral(PROJECT_ID))) {
        QColor scrim = QColor::fromRgb(b.shadow);
        scrim.setAlphaF(Colors::Scrim);
        p->setPen(Qt::NoPen);
        p->setBrush(scrim);
        p->drawRoundedRect(tvar, r, r);
    }
    p->restore();
}

void WindowFrame::tiling()
{
    // The shell draws the menu; if it is not running, just maximize
    const QString shell = QStringLiteral(PROJECT_ID ".Shell");
    auto m = QDBusMessage::createMethodCall(shell, u"/Shell"_s, shell, u"tiling"_s);
    m.setAutoStartService(false);
    auto *waiting = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m, 2000), this);
    connect(waiting, &QDBusPendingCallWatcher::finished, this, [this, waiting] {
        if (waiting->isError())
            requestToggleMaximization(Qt::LeftButton);
        waiting->deleteLater();
    });
}

WheelTurn::WheelTurn(DecorationButtonType typ, WindowFrame *decoration)
    : DecorationButton(typ, decoration, decoration)
{
    connect(this, &DecorationButton::hoveredChanged, this, [this, decoration, typ](bool above) {
        update();
        if (above)
            decoration->requestShowToolTip(translated("WindowFrame", typ == DecorationButtonType::Close ? "Close" : typ == DecorationButtonType::Minimize ? "Minimize" : decoration->window()->isMaximized() ? "Restore" : "Maximize (right click for layouts)"));
        else
            decoration->requestHideToolTip();
    });
    connect(this, &DecorationButton::pressedChanged, this, [this] { update(); });
}

void WheelTurn::paint(QPainter *p, const QRectF &)
{
    const auto *frame = static_cast<WindowFrame *>(decoration());
    const auto &b = Colors::pack(frame->settings().palette(), frame->settings().dark(), frame->settings().contrast());
    const bool closeAction = type() == DecorationButtonType::Close, red = closeAction && (isHovered() || isPressed());
    const QPointF s(geometry().left() + 16, geometry().center().y());
    p->save();
    if (!frame->window()->isActive() && !isHovered())
        p->setOpacity(p->opacity() * 0.7);
    QColor circle = QColor::fromRgba(red ? b.closeAction : isPressed() || isHovered() ? b.is_active : b.wheelTurn);
    if (red && isPressed())
        circle = circle.darker(125);
    p->setPen(Qt::NoPen);
    p->setBrush(circle);
    const qreal corner = std::min(frame->settings().corners(), Colors::WheelTurn / 2);
    p->drawRoundedRect(QRectF(s.x() - Colors::WheelTurn / 2., s.y() - Colors::WheelTurn / 2., Colors::WheelTurn, Colors::WheelTurn), corner, corner);
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(QColor::fromRgba(red ? b.fillText : b.wheelText), 1.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (closeAction) {
        p->drawLine(s + QPointF(-2.75, -2.75), s + QPointF(2.75, 2.75));
        p->drawLine(s + QPointF(2.75, -2.75), s + QPointF(-2.75, 2.75));
    } else if (type() == DecorationButtonType::Minimize) {
        p->drawLine(s + QPointF(-3, 0), s + QPointF(3, 0));
    } else if (frame->window()->isMaximized()) {
        p->drawRoundedRect(QRectF(s.x() - 3.5, s.y() - 1.5, 5, 5), 1, 1);
        p->drawPolyline(QPolygonF{s + QPointF(-1.5, -3.5), s + QPointF(3.5, -3.5), s + QPointF(3.5, 1.5)});
    } else {
        p->drawRoundedRect(QRectF(s.x() - 3, s.y() - 3, 6, 6), 1, 1);
    }
    p->restore();
}

#include "decoration.moc"
