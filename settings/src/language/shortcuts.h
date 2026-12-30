// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDBusArgument>
#include <QList>
#include <QObject>
#include <QVariantList>

// One key combination in the form KGlobalAccel sends over D-Bus
struct Chord {
    QList<int> keys{0, 0, 0, 0};
};
Q_DECLARE_METATYPE(Chord)
QDBusArgument &operator<<(QDBusArgument &to, const Chord &chord);
const QDBusArgument &operator>>(const QDBusArgument &from, Chord &chord);

// System shortcuts and shortcuts that run a program, read from and saved to KGlobalAccel
class Shortcuts : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList list MEMBER m_list NOTIFY changed)
    Q_PROPERTY(QVariantList customList MEMBER m_custom NOTIFY changed)
    Q_PROPERTY(int changedCount READ changedCount NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit Shortcuts(QObject *parent = nullptr);
    int changedCount() const;
    // The typed combination in its canonical form, empty when it cannot be used
    Q_INVOKABLE QString understood(const QString &typed) const;
    // Name of the action that already uses the combination, apart from the given one
    Q_INVOKABLE QString conflict(const QString &typed, const QString &id) const;
    Q_INVOKABLE void setShortcut(const QString &id, const QString &typed);
    Q_INVOKABLE void resetShortcut(const QString &id);
    Q_INVOKABLE void resetAll();
    Q_INVOKABLE void addCustom(const QString &name, const QString &command, const QString &typed);
    Q_INVOKABLE void removeCustom(const QString &id);
    Q_INVOKABLE void reload();
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private:
    bool assign(const QStringList &action, const QList<Chord> &keys);
    bool release(int key, const QStringList &keeper);
    QVariantList m_list, m_custom;
    QString m_error;
};
