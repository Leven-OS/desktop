// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QVariantList>

// Keyboard shortcuts: main system list, editing via KGlobalAccel D-Bus, and custom command shortcuts
class Shortcuts : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList list MEMBER m_list NOTIFY changed)
    Q_PROPERTY(QVariantList customList MEMBER m_customList NOTIFY changed)
    Q_PROPERTY(int changedCount READ changedCount NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit Shortcuts(QObject *parent = nullptr);
    int changedCount() const;
    Q_INVOKABLE QString conflict(const QString &keySequence, const QString &ignoreId = {}) const;
    Q_INVOKABLE bool setShortcut(const QString &component, const QString &action, const QString &friendlyComponent, const QString &friendlyAction, const QString &keySequence);
    Q_INVOKABLE void resetShortcut(const QString &component, const QString &action, const QString &friendlyComponent, const QString &friendlyAction, const QString &defaultKey);
    Q_INVOKABLE void resetAll();
    Q_INVOKABLE bool addCustom(const QString &name, const QString &command, const QString &keySequence);
    Q_INVOKABLE void removeCustom(const QString &id);
    Q_INVOKABLE void reload() { load(); }
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private:
    void load();
    bool applyKGlobalAccel(const QString &component, const QString &action, const QString &friendlyComponent, const QString &friendlyAction, const QString &keySequence);
    QVariantList m_list, m_customList;
    QString m_error;
};
