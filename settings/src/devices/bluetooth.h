// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "tree.h"
#include "pairing.h"
#include <QTimer>
#include <QVariantList>

// Bluetooth via BlueZ
class Bluetooth : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loaded READ loaded NOTIFY changed)
    Q_PROPERTY(bool is_running READ is_running NOTIFY changed)
    Q_PROPERTY(bool hasAdapter READ hasAdapter NOTIFY changed)
    Q_PROPERTY(bool is_on READ is_on NOTIFY changed)
    Q_PROPERTY(bool isSearching READ isSearching NOTIFY changed)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    // path, label, character, battery (-1 unknown), is_attached, working
    Q_PROPERTY(QVariantList mine MEMBER m_mine NOTIFY changed)
    Q_PROPERTY(QVariantList foundItem MEMBER m_foundItem NOTIFY changed)
    Q_PROPERTY(Pairing *pairing READ pairing CONSTANT)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit Bluetooth(QObject *parent = nullptr);
    ~Bluetooth() override;
    bool loaded() const { return m_tree.loaded(); }
    bool is_running() const { return m_tree.is_running(); }
    bool hasAdapter() const { return !m_adapter.isEmpty(); }
    bool is_on() const;
    bool isSearching() const;
    QString name() const;
    Pairing *pairing() { return &m_pairing; }
    Q_INVOKABLE void toggle(bool yes);
    Q_INVOKABLE void search(bool yes);
    Q_INVOKABLE void pair(const QString &path);
    Q_INVOKABLE void attach(const QString &path, bool yes);
    Q_INVOKABLE void forget(const QString &path);
    Q_INVOKABLE QString label(const QString &path) const;
    Q_INVOKABLE void closeError() { setError({}); }
Q_SIGNALS:
    void changed();
private:
    void build();
    void setError(const QString &text);
    Tree m_tree;
    Pairing m_pairing;
    QString m_adapter, m_error, m_workingOn;
    QVariantList m_mine, m_foundItem;
    bool m_wantsSearch = false, m_written = false;
};
