// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>

// What the system does for us (account, lock, power) and the shell's external interface
class System : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString user_time READ user_time CONSTANT)
    // At most one open surface: "menu", "quick", "sidebar", "chars", otherwise empty
    Q_PROPERTY(QString opened READ opened NOTIFY openedEdited)
    Q_PROPERTY(bool menuOpened READ isMenuOpened NOTIFY openedEdited)
    Q_PROPERTY(bool quickSettingsOpen READ isQuickSettingsOpen NOTIFY openedEdited)
    // Side panel section: 0 calendar, 1 player, 2 Stash
    Q_PROPERTY(int sidebarPart MEMBER m_part NOTIFY sidebarPartChanged)
    Q_PROPERTY(bool clipboard MEMBER m_clipboard NOTIFY clipboardChanged)
    // Active screen and top center state: 0 free, 1 window at edge, 2 fullscreen
    Q_PROPERTY(QString topScreen MEMBER m_topScreen NOTIFY topEdited)
    Q_PROPERTY(int topStatus MEMBER m_topStatus NOTIFY topEdited)
    Q_PROPERTY(bool isDragging MEMBER m_isDragging NOTIFY isDraggingChanged)
public:
    explicit System(QObject *parent = nullptr);
    QString user_time() const;
    Q_INVOKABLE QString appName(const QString &id, const QString &original) const;
    Q_INVOKABLE void lock();
    Q_INVOKABLE void turnOff() { Q_EMIT wantsShutdown(); }
    Q_INVOKABLE void shutDownViaKde();
    Q_INVOKABLE QString appIcon(const QString &id) const;
    Q_INVOKABLE void launch(const QString &id);
    Q_INVOKABLE void openSettings(const QString &page = {});
public Q_SLOTS:
    Q_SCRIPTABLE void toggleMenu();
    Q_SCRIPTABLE bool isMenuOpened() const { return m_opened == QLatin1String("menu"); }
    Q_SCRIPTABLE void showShutdown() { Q_EMIT wantsShutdown(); }
    Q_SCRIPTABLE void toggleQuickSettings();
    Q_SCRIPTABLE bool isQuickSettingsOpen() const { return m_opened == QLatin1String("quick"); }
    Q_SCRIPTABLE void toggleSidebar(int cast);
    Q_SCRIPTABLE void toggleClipboard();
    Q_SCRIPTABLE void toggleGlyphs();
    Q_SCRIPTABLE QString opened() const { return m_opened; }
    Q_SCRIPTABLE void closeUp() { open_up({}); }
    // Reported by the KWin script: window drag and pointer position
    Q_SCRIPTABLE void dragging(const QString &description) { Q_EMIT windowDrag(description); }
    Q_SCRIPTABLE void top(const QString &screen, int status) { m_topScreen = screen; m_topStatus = status; Q_EMIT topEdited(); }
    Q_SCRIPTABLE void search(const QString &text);
    Q_SCRIPTABLE void tiling() { Q_EMIT wantsTiling(); }
    // A window snapped to a part of the screen; empty = withdraw the offer
    Q_SCRIPTABLE void snapped(const QString &description) { Q_EMIT windowSnapped(description); }
    Q_SCRIPTABLE void showTiling(const QString &description) { Q_EMIT tilingPrepared(description); }
Q_SIGNALS:
    void openedEdited();
    void sidebarPartChanged();
    void clipboardChanged();
    void isDraggingChanged();
    void topEdited();
    void windowDrag(const QString &description);
    void windowSnapped(const QString &description);
    void loudness(int o);
    void searching(const QString &text);
    void wantsTiling();
    void panelIcon(int whichNumber);
    void wantsShutdown();
    void tilingPrepared(const QString &description);
private:
    void open_up(const QString &co);
    QString m_opened;
    QString m_topScreen;
    int m_topStatus = 0;
    int m_part = 0;
    bool m_clipboard = false;
    bool m_isDragging = false;
};
