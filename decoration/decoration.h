// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QVariant>
#include <KDecoration3/Decoration>
#include <KDecoration3/DecorationButton>

class Settings;

class WindowFrame : public KDecoration3::Decoration
{
    Q_OBJECT
public:
    explicit WindowFrame(QObject *parent = nullptr, const QVariantList &args = {});
    bool init() override;
    void paint(QPainter *p, const QRectF &area) override;
    const Settings &settings() const { return *m_settings; }
private:
    void arrange();
    void tvar();
    bool ownHeader() const;
    int corner() const;
    void tiling();
    std::shared_ptr<Settings> m_settings;
    KDecoration3::DecorationButton *m_closeAction = nullptr, *m_maximizeButton = nullptr, *m_minimizeButton = nullptr;
};

// Title bar button, clickable over the full bar height, close button up to the corner
class WheelTurn : public KDecoration3::DecorationButton
{
    Q_OBJECT
public:
    WheelTurn(KDecoration3::DecorationButtonType typ, WindowFrame *decoration);
    void paint(QPainter *p, const QRectF &area) override;
};
