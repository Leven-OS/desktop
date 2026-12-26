// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QAbstractListModel>
#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusServiceWatcher>
#include <QIcon>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <QWindow>
#include <functional>

// StatusNotifierItem tray list; we host the watcher if nobody else does
class Watcher : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierWatcher")
    Q_PROPERTY(QStringList RegisteredStatusNotifierItems READ entries)
    Q_PROPERTY(bool IsStatusNotifierHostRegistered READ yes)
    Q_PROPERTY(int ProtocolVersion READ version)
public:
    explicit Watcher(QObject *parent = nullptr);
    QStringList entries() const { return m_entries; }
    bool yes() const { return true; }
    int version() const { return 0; }
public Q_SLOTS:
    void RegisterStatusNotifierItem(const QString &service);
    void RegisterStatusNotifierHost(const QString &) {}
Q_SIGNALS:
    void StatusNotifierItemRegistered(const QString &);
    void StatusNotifierItemUnregistered(const QString &);
    void StatusNotifierHostRegistered();
private:
    QStringList m_entries;
    QDBusServiceWatcher m_isLive;
};

class TrayIcons : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countEdited)
public:
    enum Role { Label = Qt::UserRole + 1, Icon, OnlyMenu, Description, Mask };
    explicit TrayIcons(QObject *parent = nullptr);
    int rowCount(const QModelIndex &owner = {}) const override { return owner.isValid() ? 0 : int(m_shown.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override { return {{Label, "label"}, {Icon, "icon"}, {OnlyMenu, "onlyMenu"}, {Description, "description"}, {Mask, "mask"}}; }
    int count() const { return rowCount(); }
    // Our clicked window; without its activation token KWin will not raise the program
    Q_INVOKABLE void click(int line, int x, int y, QWindow *window);
    Q_INVOKABLE void middle(int line, int x, int y);
    Q_INVOKABLE void wheelTurn(int line, int o);
    // Menu arrives via the menu signal, a program without one shows it itself
    Q_INVOKABLE void wantMenu(int line, int x, int y);
    Q_INVOKABLE void selection(const QString &address, int id, QWindow *window);
    // White, gray or black icons vanish on our panel and get recolored
    static bool monochrome(const QIcon &icon);
    // The second tooltip part may contain markup, the panel shows text only
    static QString hintLabel(const QVariant &tooltip, QString *headline);
    static QIcon fromPicture(const QVariant &pole);
    static QVariantList expand(const QVariant &tiling);
Q_SIGNALS:
    void countEdited();
    void withoutActivationToken();
    void menu(const QString &address, const QVariantList &entries, int x);
private Q_SLOTS:
    void add(const QString &address);
    void remove(const QString &address);
    void change();
private:
    struct Program { QString address, service, path, menu, label, description; QIcon icon; bool mask = false, onlyMenu = false, passive = true; };
    void load(const QString &address);
    void align();
    void withActivationToken(const Program &p, QWindow *window, const std::function<void()> &co);
    void invoke(const Program &p, const QString &method_name, const QVariantList &arguments);
    QList<Program> m_programs;
    QList<int> m_shown;
    QSet<QString> m_pending;
    QTimer m_reread;
};
