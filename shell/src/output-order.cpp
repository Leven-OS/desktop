// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "output-order.h"
#include <cstring>
#include <utility>
#include <wayland-client.h>
#include "wayland-kde-output-order-v1-client-protocol.h"

struct OutputOrder::Listeners {
    static constexpr kde_output_order_v1_listener order = {
        .output = [](void *d, kde_output_order_v1 *, const char *name) {
            auto *ja = static_cast<OutputOrder *>(d);
            if (ja->m_next.isEmpty())
                ja->m_next = QString::fromUtf8(name);
        },
        .done = [](void *d, kde_output_order_v1 *) {
            auto *ja = static_cast<OutputOrder *>(d);
            if (const QString first = std::exchange(ja->m_next, {}); first != ja->m_main) {
                ja->m_main = first;
                Q_EMIT ja->changed(first);
            }
        },
    };
    static constexpr wl_registry_listener registry = {
        .global = [](void *d, wl_registry *r, uint32_t id, const char *interface, uint32_t) {
            auto *ja = static_cast<OutputOrder *>(d);
            if (strcmp(interface, kde_output_order_v1_interface.name))
                return;
            ja->m_order = static_cast<kde_output_order_v1 *>(wl_registry_bind(r, id, &kde_output_order_v1_interface, 1));
            kde_output_order_v1_add_listener(ja->m_order, &order, ja);
        },
        .global_remove = [](void *, wl_registry *, uint32_t) {},
    };
};

OutputOrder::OutputOrder(wl_display *connection, QObject *parent) : QObject(parent)
{
    if (!connection)
        return;
    m_registry = wl_display_get_registry(connection);
    wl_registry_add_listener(m_registry, &Listeners::registry, this);
    wl_display_roundtrip(connection);
    wl_display_roundtrip(connection);
}

OutputOrder::~OutputOrder()
{
    // Qt closes the connection after us, events would hit freed objects
    if (m_order)
        kde_output_order_v1_destroy(m_order);
    if (m_registry)
        wl_registry_destroy(m_registry);
}
