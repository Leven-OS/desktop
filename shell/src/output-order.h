// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QString>

struct wl_display;
struct wl_registry;
struct kde_output_order_v1;

// Name of the main display as chosen in Settings, KWin lists it first
class OutputOrder : public QObject
{
    Q_OBJECT
public:
    explicit OutputOrder(wl_display *connection, QObject *parent = nullptr);
    ~OutputOrder() override;
    QString main() const { return m_main; }
Q_SIGNALS:
    void changed(const QString &main);
private:
    struct Listeners;
    wl_registry *m_registry = nullptr;
    kde_output_order_v1 *m_order = nullptr;
    QString m_main, m_next;
};
