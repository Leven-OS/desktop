// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QPoint>
#include <functional>
#include <QSize>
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
    // id, label, isOn, main, sizes, scale % options, rates in mHz, position to primary
    Q_PROPERTY(QVariantList list READ list NOTIFY changed)
    // A change awaits confirmation, otherwise it reverts shortly
    Q_PROPERTY(bool waiting READ waiting NOTIFY changed)
    Q_PROPERTY(bool error MEMBER m_error NOTIFY changed)
public:
    explicit Screens(wl_display *connection, QObject *parent = nullptr);
    ~Screens() override;
    QVariantList list() const;
    Q_INVOKABLE void setScaleFactor(uint id, int percent);
    bool waiting() const { return !m_back.empty(); }
    Q_INVOKABLE void setResolution(uint id, const QString &widthXHeight);
    Q_INVOKABLE void setFrequency(uint id, int mhz);
    Q_INVOKABLE void setRotation(uint id, int transform);
    Q_INVOKABLE void setMirror(uint id, const QString &sourceUuid);
    Q_INVOKABLE void setVrrPolicy(uint id, int policy);
    Q_INVOKABLE void setHdr(uint id, bool yes);
    Q_INVOKABLE void setIccProfile(uint id, const QString &path);
    Q_INVOKABLE void setMain(uint id);
    Q_INVOKABLE void setSpot(uint id, const QString &kde);
    Q_INVOKABLE void turn_on(uint id, bool yes);
    Q_INVOKABLE void keep();
    Q_INVOKABLE void undoButton();
    Q_INVOKABLE void setHighestFrequency(uint id);
Q_SIGNALS:
    void changed();
private:
    struct ModeKind { kde_output_device_mode_v2 *mode; QSize extent; Screens *ja; int frequency = 0; bool recommended = false; };
    struct ScreenView {
        Screens *ja;
        uint32_t id;
        kde_output_device_v2 *devices;
        QString label, connector, uuid, replicationSource;
        double scaleFactor = 1;
        bool isOn = true;
        QPoint spot;
        int turn_angle = 0;
        uint32_t capabilities = 0, vrrPolicy = 0;
        bool hdr = false;
        QString iccProfilePath;
        kde_output_device_mode_v2 *mode = nullptr;
        std::vector<std::unique_ptr<ModeKind>> modes;
        QSize extent() const;
        QSize onDesktopArea() const;
    };
    struct Original { uint32_t id; QSize extent; int frequency; bool isOn; QPoint spot; int turn_angle; QString replicationSource; };
    struct Listeners;
    ScreenView *find(uint32_t id) const;
    ScreenView *main() const;
    static ModeKind *mode(const ScreenView &o, QSize extent, int mhz);
    void proved(bool confirmButton, const std::function<void(kde_output_configuration_v2 *)> &co);
    void align(kde_output_configuration_v2 *k, const ScreenView *changedOne, QSize freshOne) const;
    wl_registry *m_registry = nullptr;
    kde_output_management_v2 *m_management = nullptr;
    std::vector<std::unique_ptr<ScreenView>> m_screens;
    kde_output_order_v1 *m_order = nullptr;
    QStringList m_nameOrder, m_newNames;
    std::vector<Original> m_back;
    bool m_error = false;
};
