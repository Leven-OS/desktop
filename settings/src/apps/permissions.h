// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QHash>
#include <QObject>
#include <QVariantList>

// Permissions of one app: flatpak override, or our sandbox for Windows programs
class Access : public QObject
{
    Q_OBJECT
    // id, label, icon, kind (flatpak, windows, appimage, system), store (its id in the App Store), launcher, system (part of it), protect, version
    Q_PROPERTY(QVariantList list MEMBER m_list NOTIFY listChanged)
    // Shown app: smi (allowed now), wanted (at install), changed
    Q_PROPERTY(QVariantMap revealed MEMBER m_revealed NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit Access(QObject *parent = nullptr);
    Q_INVOKABLE void load();
    Q_INVOKABLE void reveal(const QString &id);
    Q_INVOKABLE void apply(const QString &permission, bool yes);
    Q_INVOKABLE void undo();
    // Removal is done by the App Store, it shows what else would go
    Q_INVOKABLE void removeInStore();
    Q_INVOKABLE void openApp() const;
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }

    // Flatpak layers: app metadata, system, user changes; "!x" removes a permission
    struct Layers {
        QStringList files, sockets, devices, sharedWith;
        QStringList bus;
        void add(const QByteArray &contents);
        QStringList permissions() const;
    };
    static QStringList change(const QString &permission, bool yes, const Layers &ted, const Layers &originally);
Q_SIGNALS:
    void listChanged();
    void changed();
private:
    void describe();
    void restore();
    void flatpak(const QStringList &a);
    QVariantList m_list;
    QVariantMap m_revealed;
    QString m_error;
};
