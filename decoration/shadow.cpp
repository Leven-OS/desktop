// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "shadow.h"
#include "colors.h"
#include <QPainter>
#include <vector>

// Blurred rounded rectangle; the inside is cut out so translucent windows do not darken
static QImage shadowImage(int margin, int innerContent, int corner, const QColor &tint, float strength)
{
    constexpr int offset = 20, narrowing = 14, cornerRadius = 19;
    const int n = 2 * (margin + innerContent) + 1;
    QImage tvar(n, n, QImage::Format_Alpha8);
    tvar.fill(0);
    {
        QPainter p(&tvar);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::black);
        p.drawRoundedRect(QRectF(margin, margin, n - 2 * margin, n - 2 * margin).adjusted(narrowing, narrowing, -narrowing, -narrowing).translated(0, offset), corner, corner);
    }
    std::vector<float> a(n * n), b(n * n);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            a[y * n + x] = tvar.constScanLine(y)[x] / 255.f;
    // Three box blur passes in both directions approximate a Gaussian blur
    for (int i = 0; i < 6; ++i) {
        const int step = i % 2 ? n : 1, series = i % 2 ? 1 : n;
        for (int r = 0; r < n; ++r) {
            float sum = 0;
            for (int k = -cornerRadius; k < n; ++k) {
                if (k + cornerRadius < n) sum += a[r * series + (k + cornerRadius) * step];
                if (k - cornerRadius - 1 >= 0) sum -= a[r * series + (k - cornerRadius - 1) * step];
                if (k >= 0) b[r * series + k * step] = sum / (2 * cornerRadius + 1);
            }
        }
        std::swap(a, b);
    }
    QImage image(n, n, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            const float s = std::min(1.f, a[y * n + x]) * strength;
            reinterpret_cast<QRgb *>(image.scanLine(y))[x] = qPremultiply(qRgba(tint.red(), tint.green(), tint.blue(), int(s * 255)));
        }
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::black);
    p.drawRoundedRect(QRectF(margin, margin, n - 2 * margin, n - 2 * margin), corner, corner);
    return image;
}

std::shared_ptr<KDecoration3::DecorationShadow> windowShadow(int corner, QRgb tint, bool is_active)
{
    static struct Saved { std::weak_ptr<KDecoration3::DecorationShadow> shadow; int corner = -1; QRgb tint = 0; } savedData[2];
    auto &[latest, m_corner, m_tint] = savedData[is_active];
    if (auto s = latest.lock(); s && corner == m_corner && tint == m_tint)
        return s;
    constexpr int margin = Colors::ShadowOverhang, innerContent = 88;
    auto s = std::make_shared<KDecoration3::DecorationShadow>();
    s->setPadding(QMarginsF(margin, margin, margin, margin));
    s->setInnerShadowRect(QRectF(margin + innerContent, margin + innerContent, 1, 1));
    s->setShadow(shadowImage(margin, innerContent, corner, QColor::fromRgb(tint), is_active ? 0.95f : 0.5f));
    latest = s;
    m_corner = corner;
    m_tint = tint;
    return s;
}
