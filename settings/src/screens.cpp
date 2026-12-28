// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "screens.h"
#include <QRect>
#include <algorithm>
#include <cstring>
#include <map>
#include <utility>
#include <wayland-client.h>
#include "wayland-kde-output-device-v2-client-protocol.h"
#include "wayland-kde-output-management-v2-client-protocol.h"
#include "wayland-kde-output-order-v1-client-protocol.h"

using namespace Qt::StringLiterals;

// Minimum screen size left so the menu fits above the panel
static constexpr QSize Least(1024, 720);

struct Screens::Listeners {
    template<typename... A> static void nothing(void *, kde_output_device_v2 *, A...) {}
    static ScreenView *o(void *d) { return static_cast<ScreenView *>(d); }

    static constexpr kde_output_device_mode_v2_listener mode = {
        .size = [](void *d, kde_output_device_mode_v2 *, int32_t w, int32_t h) { static_cast<ModeKind *>(d)->extent = {w, h}; },
        .refresh = [](void *d, kde_output_device_mode_v2 *, int32_t mhz) { static_cast<ModeKind *>(d)->frequency = mhz; },
        .preferred = [](void *d, kde_output_device_mode_v2 *) { static_cast<ModeKind *>(d)->recommended = true; },
        .removed = [](void *d, kde_output_device_mode_v2 *m) {
            for (auto &ob : static_cast<ModeKind *>(d)->ja->m_screens) {
                if (ob->mode == m)
                    ob->mode = nullptr;
                if (std::erase_if(ob->modes, [m](const auto &r) { return r->mode == m; }))
                    break;
            }
            kde_output_device_mode_v2_destroy(m);
        },
        // KWin 6.6 sends it even to older versions, the app would crash without a listener
        .flags = [](void *, kde_output_device_mode_v2 *, uint32_t) {},
    };
    // Bound up to version 13 (rotation, mirroring, VRR, HDR, ICC)
    static constexpr kde_output_device_v2_listener devices = {
        .geometry = [](void *d, kde_output_device_v2 *, int32_t x, int32_t y, int32_t, int32_t, int32_t, const char *vendor, const char *model, int32_t turn_angle) {
            o(d)->spot = {x, y};
            o(d)->turn_angle = turn_angle;
            o(d)->label = (QString::fromUtf8(vendor) + u' ' + QString::fromUtf8(model)).simplified();
        },
        .current_mode = [](void *d, kde_output_device_v2 *, kde_output_device_mode_v2 *m) { o(d)->mode = m; },
        .mode = [](void *d, kde_output_device_v2 *, kde_output_device_mode_v2 *m) {
            auto &r = o(d)->modes.emplace_back(new ModeKind{m, {}, o(d)->ja});
            kde_output_device_mode_v2_add_listener(m, &mode, r.get());
        },
        .done = [](void *d, kde_output_device_v2 *) { Q_EMIT o(d)->ja->changed(); },
        .scale = [](void *d, kde_output_device_v2 *, wl_fixed_t f) { o(d)->scaleFactor = wl_fixed_to_double(f); },
        .edid = nothing,
        .enabled = [](void *d, kde_output_device_v2 *, int32_t yes) { o(d)->isOn = yes; },
        .uuid = [](void *d, kde_output_device_v2 *, const char *u) { o(d)->uuid = QString::fromUtf8(u); },
        .serial_number = nothing,
        .eisa_id = nothing,
        .capabilities = [](void *d, kde_output_device_v2 *, uint32_t c) { o(d)->capabilities = c; },
        .overscan = nothing,
        .vrr_policy = [](void *d, kde_output_device_v2 *, uint32_t p) { o(d)->vrrPolicy = p; },
        .rgb_range = nothing,
        .name = [](void *d, kde_output_device_v2 *, const char *j) { o(d)->connector = QString::fromUtf8(j); },
        .high_dynamic_range = [](void *d, kde_output_device_v2 *, uint32_t h) { o(d)->hdr = h != 0; },
        .sdr_brightness = nothing,
        .wide_color_gamut = nothing,
        .auto_rotate_policy = nothing,
        .icc_profile_path = [](void *d, kde_output_device_v2 *, const char *p) { o(d)->iccProfilePath = QString::fromUtf8(p); },
        .brightness_metadata = nothing,
        .brightness_overrides = nothing,
        .sdr_gamut_wideness = nothing,
        .color_profile_source = nothing,
        .brightness = nothing,
        .color_power_tradeoff = nothing,
        .dimming = nothing,
        .replication_source = [](void *d, kde_output_device_v2 *, const char *s) { o(d)->replicationSource = QString::fromUtf8(s); },
    };
    static constexpr kde_output_order_v1_listener order = {
        .output = [](void *d, kde_output_order_v1 *, const char *j) { static_cast<Screens *>(d)->m_newNames << QString::fromUtf8(j); },
        .done = [](void *d, kde_output_order_v1 *) {
            auto *ja = static_cast<Screens *>(d);
            ja->m_nameOrder = std::exchange(ja->m_newNames, {});
            Q_EMIT ja->changed();
        },
    };
    static constexpr wl_registry_listener registry = {
        .global = [](void *d, wl_registry *r, uint32_t id, const char *j, uint32_t version) {
            auto *ja = static_cast<Screens *>(d);
            if (!strcmp(j, kde_output_management_v2_interface.name)) {
                ja->m_management = static_cast<kde_output_management_v2 *>(wl_registry_bind(r, id, &kde_output_management_v2_interface, std::min(version, 13u)));
            } else if (!strcmp(j, kde_output_order_v1_interface.name)) {
                ja->m_order = static_cast<kde_output_order_v1 *>(wl_registry_bind(r, id, &kde_output_order_v1_interface, 1));
                kde_output_order_v1_add_listener(ja->m_order, &order, ja);
            } else if (!strcmp(j, kde_output_device_v2_interface.name)) {
                auto *z = static_cast<kde_output_device_v2 *>(wl_registry_bind(r, id, &kde_output_device_v2_interface, std::min(version, 13u)));
                auto &freshOne = ja->m_screens.emplace_back(new ScreenView{.ja = ja, .id = id, .devices = z});
                kde_output_device_v2_add_listener(z, &devices, freshOne.get());
            }
        },
        .global_remove = [](void *d, wl_registry *, uint32_t id) {
            auto *ja = static_cast<Screens *>(d);
            for (auto &ob : ja->m_screens)
                if (ob->id == id) {
                    for (auto &r : ob->modes)
                        kde_output_device_mode_v2_destroy(r->mode);
                    kde_output_device_v2_destroy(ob->devices);
                }
            if (std::erase_if(ja->m_screens, [id](const auto &ob) { return ob->id == id; }))
                Q_EMIT ja->changed();
        },
    };
    static void done(void *d, kde_output_configuration_v2 *k, bool error)
    {
        auto *ja = static_cast<Screens *>(d);
        kde_output_configuration_v2_destroy(k);
        ja->m_error = error;
        if (error)
            ja->m_back.clear();
        Q_EMIT ja->changed();
    }
    static constexpr kde_output_configuration_v2_listener change = {
        .applied = [](void *d, kde_output_configuration_v2 *k) { done(d, k, false); },
        .failed = [](void *d, kde_output_configuration_v2 *k) { done(d, k, true); },
        .failure_reason = [](void *, kde_output_configuration_v2 *, const char *) {},
    };
};

Screens::Screens(wl_display *connection, QObject *parent) : QObject(parent)
{
    if (!connection)
        return;
    m_registry = wl_display_get_registry(connection);
    wl_registry_add_listener(m_registry, &Listeners::registry, this);
    wl_display_roundtrip(connection);
    wl_display_roundtrip(connection);
}

Screens::~Screens()
{
    // Qt closes the connection after us, events would hit freed objects
    for (auto &ob : m_screens) {
        for (auto &r : ob->modes)
            kde_output_device_mode_v2_destroy(r->mode);
        kde_output_device_v2_destroy(ob->devices);
    }
    if (m_order)
        kde_output_order_v1_destroy(m_order);
    if (m_management)
        kde_output_management_v2_destroy(m_management);
    if (m_registry)
        wl_registry_destroy(m_registry);
}

QSize Screens::ScreenView::extent() const
{
    for (const auto &r : modes)
        if (r->mode == mode)
            return r->extent;
    return {};
}

QSize Screens::ScreenView::onDesktopArea() const
{
    const QSize v = extent();
    return (turn_angle % 2 ? v.transposed() : v) / scaleFactor;
}
Screens::ScreenView *Screens::find(uint32_t id) const
{
    const auto o = std::ranges::find(m_screens, id, [](const auto &o) { return o->id; });
    return o == m_screens.end() ? nullptr : o->get();
}
Screens::ScreenView *Screens::main() const
{
    for (const auto &j : m_nameOrder)
        for (const auto &o : m_screens)
            if (o->isOn && o->connector == j)
                return o.get();
    return m_screens.empty() ? nullptr : m_screens.front().get();
}
// At the same resolution the closest refresh rate, 0 = highest
Screens::ModeKind *Screens::mode(const ScreenView &o, QSize extent, int mhz)
{
    ModeKind *best = nullptr;
    for (const auto &r : o.modes)
        if (r->extent == extent && (!best || (mhz ? std::abs(r->frequency - mhz) < std::abs(best->frequency - mhz) : r->frequency > best->frequency)))
            best = r.get();
    return best;
}

QVariantList Screens::list() const
{
    QVariantList s;
    if (!m_management)
        return s;
    const auto *first = main();
    for (const auto &ob : m_screens) {
        const QSize v = ob->extent();
        if (v.isEmpty() && ob->modes.empty())
            continue;
        const int ted = qRound(ob->scaleFactor * 100);
        // A rotated screen has swapped sides, so compare longer with longer
        const int longerSide = std::max(v.width(), v.height()), shorterSide = std::min(v.width(), v.height());
        QVariantList options;
        for (int p : {100, 125, 150, 175, 200})
            if (p == 100 || p == ted || (longerSide * 100 / p >= Least.width() && shorterSide * 100 / p >= Least.height()))
                options << p;
        if (!options.contains(ted))
            options << ted;
        // Each resolution and rate once, highest first; 59.94 and 60 Hz count as one
        std::map<std::pair<int, int>, bool, std::greater<>> sizes;
        std::map<int, int, std::greater<>> hz;
        int frequency = 0;
        for (const auto &r : ob->modes) {
            if (r->extent.width() >= 800 && r->extent.height() >= 600)
                sizes[{r->extent.width(), r->extent.height()}] |= r->recommended;
            if (r->extent == v)
                hz[qRound(r->frequency / 1000.0)] = std::max(hz[qRound(r->frequency / 1000.0)], r->frequency);
            if (r->mode == ob->mode)
                frequency = r->frequency;
        }
        QVariantList resolution, allFrequencies;
        for (const auto &[wh, recommendedSize] : sizes)
            resolution << QVariantMap{{u"id"_s, u"%1x%2"_s.arg(wh.first).arg(wh.second)}, {u"label"_s, (recommendedSize ? tr("%1 × %2 (recommended)") : tr("%1 × %2")).arg(wh.first).arg(wh.second)}};
        for (const auto &[whole, mhz] : hz)
            allFrequencies << QVariantMap{{u"id"_s, QString::number(whole)}, {u"label"_s, tr("%1 Hz").arg(whole)}, {u"mhz"_s, mhz}};
        QString spot = u"toRight"_s;
        if (first && first != ob.get()) {
            const QRect a(first->spot, first->onDesktopArea()), b(ob->spot, ob->onDesktopArea());
            spot = b.right() < a.left() + 1 ? u"toLeft"_s : b.left() > a.right() - 1 ? u"toRight"_s : b.center().y() < a.center().y() ? u"onTop"_s : u"below"_s;
        }
        s << QVariantMap{{u"id"_s, ob->id}, {u"label"_s, ob->label.isEmpty() ? ob->connector : ob->label}, {u"uuid"_s, ob->uuid}, {u"isOn"_s, ob->isOn}, {u"main"_s, first == ob.get()},
                         {u"breadth"_s, v.width()}, {u"tallness"_s, v.height()}, {u"scaleFactor"_s, ted}, {u"options"_s, options}, {u"resolution"_s, resolution}, {u"frequency"_s, allFrequencies},
                         {u"hz"_s, QString::number(qRound(frequency / 1000.0))}, {u"spot"_s, spot}, {u"turn"_s, ob->turn_angle},
                         {u"mirrorOf"_s, ob->replicationSource}, {u"canMirror"_s, kde_output_management_v2_get_version(m_management) >= 13 && first && !first->uuid.isEmpty()},
                         {u"mainUuid"_s, first ? first->uuid : QString()}, {u"mainLabel"_s, first ? (first->label.isEmpty() ? first->connector : first->label) : QString()},
                         {u"supportsVrr"_s, (ob->capabilities & 2u) != 0}, {u"vrrPolicy"_s, int(ob->vrrPolicy)},
                         {u"supportsHdr"_s, (ob->capabilities & 8u) != 0 && kde_output_management_v2_get_version(m_management) >= 4}, {u"hdr"_s, ob->hdr},
                         {u"supportsIcc"_s, (ob->capabilities & 64u) != 0 && kde_output_management_v2_get_version(m_management) >= 6}, {u"iccProfile"_s, ob->iccProfilePath}};
    }
    return s;
}

void Screens::proved(bool confirmButton, const std::function<void(kde_output_configuration_v2 *)> &co)
{
    if (!m_management)
        return;
    if (confirmButton && m_back.empty())
        for (const auto &o : m_screens) {
            const auto r = std::ranges::find(o->modes, o->mode, [](const auto &r) { return r->mode; });
            m_back.push_back({o->id, o->extent(), r == o->modes.end() ? 0 : (*r)->frequency, o->isOn, o->spot, o->turn_angle, o->replicationSource});
        }
    auto *k = kde_output_management_v2_create_configuration(m_management);
    kde_output_configuration_v2_add_listener(k, &Listeners::change, this);
    co(k);
    kde_output_configuration_v2_apply(k);
}

void Screens::align(kde_output_configuration_v2 *k, const ScreenView *changedOne, QSize freshOne) const
{
    const QSize difference = freshOne - changedOne->onDesktopArea();
    for (const auto &o : m_screens) {
        if (o.get() == changedOne || !o->isOn)
            continue;
        QPoint p = o->spot;
        if (p.x() >= changedOne->spot.x() + changedOne->onDesktopArea().width())
            p.rx() += difference.width();
        else if (p.y() >= changedOne->spot.y() + changedOne->onDesktopArea().height())
            p.ry() += difference.height();
        if (p != o->spot)
            kde_output_configuration_v2_position(k, o->devices, p.x(), p.y());
    }
}

void Screens::setResolution(uint id, const QString &co)
{
    const auto *o = find(id);
    const QSize v(co.section(u'x', 0, 0).toInt(), co.section(u'x', 1).toInt());
    auto *r = o ? mode(*o, v, 0) : nullptr;
    if (!r || v == o->extent())
        return;
    proved(true, [&](auto *k) {
        kde_output_configuration_v2_mode(k, o->devices, r->mode);
        align(k, o, (o->turn_angle % 2 ? v.transposed() : v) / o->scaleFactor);
    });
}

void Screens::setFrequency(uint id, int mhz)
{
    const auto *o = find(id);
    auto *r = o ? mode(*o, o->extent(), mhz) : nullptr;
    if (r && r->mode != o->mode)
        proved(true, [&](auto *k) { kde_output_configuration_v2_mode(k, o->devices, r->mode); });
}

void Screens::setRotation(uint id, int transform)
{
    const auto *o = find(id);
    if (!o || o->turn_angle == transform || transform < 0 || transform > 3)
        return;
    const QSize v = o->extent();
    proved(true, [&](auto *k) {
        kde_output_configuration_v2_transform(k, o->devices, transform);
        align(k, o, (transform % 2 ? v.transposed() : v) / o->scaleFactor);
    });
}

void Screens::setMirror(uint id, const QString &sourceUuid)
{
    const auto *o = find(id);
    if (!o || !m_management || kde_output_management_v2_get_version(m_management) < 13 || o->replicationSource == sourceUuid)
        return;
    proved(true, [&](auto *k) {
        kde_output_configuration_v2_set_replication_source(k, o->devices, sourceUuid.toUtf8().constData());
    });
}

void Screens::setVrrPolicy(uint id, int policy)
{
    const auto *o = find(id);
    if (!o || policy < 0 || policy > 2 || int(o->vrrPolicy) == policy)
        return;
    proved(false, [&](auto *k) { kde_output_configuration_v2_set_vrr_policy(k, o->devices, uint32_t(policy)); });
}

void Screens::setHdr(uint id, bool yes)
{
    const auto *o = find(id);
    if (!o || !m_management || kde_output_management_v2_get_version(m_management) < 4 || o->hdr == yes)
        return;
    proved(true, [&](auto *k) { kde_output_configuration_v2_set_high_dynamic_range(k, o->devices, yes ? 1u : 0u); });
}

void Screens::setIccProfile(uint id, const QString &path)
{
    const auto *o = find(id);
    if (!o || !m_management || kde_output_management_v2_get_version(m_management) < 6 || o->iccProfilePath == path)
        return;
    proved(false, [&](auto *k) { kde_output_configuration_v2_set_icc_profile_path(k, o->devices, path.toUtf8().constData()); });
}

void Screens::setMain(uint id)
{
    if (const auto *o = find(id); o && o->isOn && o != main() && m_management && kde_output_management_v2_get_version(m_management) >= 2)
        proved(false, [&](auto *k) { kde_output_configuration_v2_set_primary_output(k, o->devices); });
}

// Relative to the primary screen, aligned top or left; KWin wants the layout to start at zero
void Screens::setSpot(uint id, const QString &kde)
{
    const auto *o = find(id), *first = main();
    if (!o || !first || o == first)
        return;
    const QSize a = first->onDesktopArea(), b = o->onDesktopArea();
    std::map<const ScreenView *, QPoint> newer;
    for (const auto &x : m_screens)
        if (x->isOn)
            newer[x.get()] = x->spot - first->spot;
    newer[o] = kde == u"toLeft"_s ? QPoint(-b.width(), 0) : kde == u"onTop"_s ? QPoint(0, -b.height()) : kde == u"below"_s ? QPoint(0, a.height()) : QPoint(a.width(), 0);
    for (auto &[x, p] : newer)
        while (x != o && x != first && std::ranges::any_of(newer, [&](const auto &d) { return d.first != x && QRect(d.second, d.first->onDesktopArea()).intersects(QRect(p, x->onDesktopArea())); }))
            p.rx() += kde == u"toLeft"_s ? -b.width() : b.width();
    QPoint corner;
    for (const auto &[x, p] : newer)
        corner = {std::min(corner.x(), p.x()), std::min(corner.y(), p.y())};
    proved(false, [&](auto *k) {
        for (const auto &[x, p] : newer)
            kde_output_configuration_v2_position(k, x->devices, (p - corner).x(), (p - corner).y());
    });
}

void Screens::turn_on(uint id, bool yes)
{
    const auto *o = find(id);
    const auto onCount = std::ranges::count_if(m_screens, [](const auto &x) { return x->isOn; });
    if (o && o->isOn != yes && (yes || onCount > 1))
        proved(true, [&](auto *k) { kde_output_configuration_v2_enable(k, o->devices, yes); });
}

void Screens::keep()
{
    m_back.clear();
    Q_EMIT changed();
}

void Screens::undoButton()
{
    const auto back = std::exchange(m_back, {});
    if (back.empty())
        return;
    proved(false, [&](auto *k) {
        for (const auto &p : back)
            if (const auto *o = find(p.id)) {
                kde_output_configuration_v2_enable(k, o->devices, p.isOn);
                if (auto *r = mode(*o, p.extent, p.frequency))
                    kde_output_configuration_v2_mode(k, o->devices, r->mode);
                kde_output_configuration_v2_position(k, o->devices, p.spot.x(), p.spot.y());
                kde_output_configuration_v2_transform(k, o->devices, p.turn_angle);
                if (m_management && kde_output_management_v2_get_version(m_management) >= 13)
                    kde_output_configuration_v2_set_replication_source(k, o->devices, p.replicationSource.toUtf8().constData());
            }
    });
    Q_EMIT changed();
}

void Screens::setHighestFrequency(uint id)
{
    for (const auto &ob : m_screens) {
        if (ob->id != id || !m_management)
            continue;
        const auto ted = std::ranges::find(ob->modes, ob->mode, [](const auto &r) { return r->mode; });
        if (ted == ob->modes.end())
            continue;
        const ModeKind *best = ted->get();
        for (const auto &r : ob->modes)
            if (r->extent == best->extent && r->frequency > best->frequency)
                best = r.get();
        if (best == ted->get())
            continue;
        auto *k = kde_output_management_v2_create_configuration(m_management);
        kde_output_configuration_v2_add_listener(k, &Listeners::change, this);
        kde_output_configuration_v2_mode(k, ob->devices, best->mode);
        kde_output_configuration_v2_apply(k);
    }
}

void Screens::setScaleFactor(uint id, int percent)
{
    for (const auto &ob : m_screens)
        if (ob->id == id && m_management && qRound(ob->scaleFactor * 100) != percent) {
            auto *k = kde_output_management_v2_create_configuration(m_management);
            kde_output_configuration_v2_add_listener(k, &Listeners::change, this);
            kde_output_configuration_v2_scale(k, ob->devices, wl_fixed_from_double(percent / 100.0));
            kde_output_configuration_v2_apply(k);
        }
}
