// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QPoint>
#include <QQuickWindow>
#include <functional>
#include <QSize>
#include <QUrl>
#include <QStringList>
#include <QVariantList>
#include <memory>
#include <vector>

struct wl_display;
struct wl_registry;
struct kde_output_device_v2;
struct kde_output_device_mode_v2;
struct kde_output_management_v2;
struct kde_output_configuration_v2;
struct kde_output_order_v1;

// Connected screens and their scale; KWin stores the values, here they are read and changed
class Screens : public QObject
{
    Q_OBJECT
    // id, number, label, isOn, main, sizes, scale % options, rates in mHz, turn, place on the desktop
    Q_PROPERTY(QVariantList list READ list NOTIFY changed)
    // A change awaits confirmation, otherwise it reverts shortly
    Q_PROPERTY(bool waiting READ waiting NOTIFY changed)
    Q_PROPERTY(bool error MEMBER m_error NOTIFY changed)
    // Screens show the picture of another one
    Q_PROPERTY(bool mirrored READ mirrored NOTIFY changed)
    Q_PROPERTY(bool canMirror READ canMirror NOTIFY changed)
public:
    explicit Screens(wl_display *connection, QObject *parent = nullptr);
    ~Screens() override;
    QVariantList list() const;
    Q_INVOKABLE void setScaleFactor(uint id, int percent);
    bool waiting() const { return !m_back.empty(); }
    Q_INVOKABLE void setResolution(uint id, const QString &widthXHeight);
    Q_INVOKABLE void setFrequency(uint id, int mhz);
    Q_INVOKABLE void setMain(uint id);
    // Places of all turned-on screens, items: id, x, y; reverts unless confirmed
    Q_INVOKABLE void arrange(const QVariantList &places);
    // Items: x, y, width, height; returns them edge to edge around the dropped one
    Q_INVOKABLE QVariantList settled(const QVariantList &screens, int moved) const;
    // 0 landscape, 1 portrait, 2 and 3 the same upside down
    Q_INVOKABLE void setTurn(uint id, int quarters);
    bool mirrored() const;
    bool canMirror() const;
    // All show the main screen's picture, or stand side by side again
    Q_INVOKABLE void setMirrored(bool yes);
    // Puts a window on top of one screen, call before showing it
    Q_INVOKABLE void pin(QQuickWindow *window, const QString &connector) const;
    Q_INVOKABLE void turn_on(uint id, bool yes);
    Q_INVOKABLE void keep();
    Q_INVOKABLE void undoButton();
    Q_INVOKABLE void setHighestFrequency(uint id);
    Q_INVOKABLE void setVrrPolicy(uint id, int policy);
    Q_INVOKABLE void setHdr(uint id, bool yes);
    // An empty path returns to the display's own colors
    Q_INVOKABLE void setIccProfile(uint id, const QUrl &file);
Q_SIGNALS:
    void changed();
private:
    struct ModeKind { kde_output_device_mode_v2 *mode; QSize extent; Screens *ja; int frequency = 0; bool recommended = false; };
    struct ScreenView {
        Screens *ja;
        uint32_t id;
        kde_output_device_v2 *devices;
        QString label, connector, uuid, source;
        double scaleFactor = 1;
        bool isOn = true, hdr = false;
        uint32_t capabilities = 0, vrrPolicy = 0;
        QString iccProfile;
        QPoint spot;
        int turn_angle = 0;
        kde_output_device_mode_v2 *mode = nullptr;
        std::vector<std::unique_ptr<ModeKind>> modes;
        QSize extent() const;
        QSize onDesktopArea() const;
    };
    struct Original { uint32_t id; QSize extent; int frequency; bool isOn; QPoint spot; int turn_angle; QString source; };
    struct Listeners;
    ScreenView *find(uint32_t id) const;
    ScreenView *main() const;
    static ModeKind *mode(const ScreenView &o, QSize extent, int mhz);
    void proved(bool confirmButton, const std::function<void(kde_output_configuration_v2 *)> &co);
    void align(kde_output_configuration_v2 *k, const ScreenView *changedOne, QSize freshOne) const;
    void apply(const std::function<void(kde_output_configuration_v2 *)> &co);
    wl_registry *m_registry = nullptr;
    kde_output_management_v2 *m_management = nullptr;
    std::vector<std::unique_ptr<ScreenView>> m_screens;
    kde_output_order_v1 *m_order = nullptr;
    QStringList m_nameOrder, m_newNames;
    std::vector<Original> m_back;
    bool m_error = false;
};
