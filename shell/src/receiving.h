// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "sharing.h"
#include <QHash>
#include <QStringList>

// Shows items received from the phone as notifications and performs the chosen action
class Receiving : public QObject
{
    Q_OBJECT
public:
    struct Card { QString headline, text, icon; QStringList action; };
    // Card appearance; received text is hidden, it may be a password
    static Card card(const QVariantMap &vec, bool uncovered = false);
    static Card outgoingCard(const QVariantMap &vec);
    explicit Receiving(QObject *parent = nullptr);
    Sharing *sharing() { return &m_sharing; }
private Q_SLOTS:
    void action(uint notification, const QString &whichOne);
    void closed(uint notification, uint proc);
private:
    void reveal(const QVariantMap &vec, bool uncovered = false);
    void handle(uint notification);
    void alignProtection();
    void sending(const QVariantMap &vec);
    void showOutgoing(const QVariantMap &vec);
    QHash<qulonglong, uint> m_outgoing;
    QHash<qulonglong, QVariantMap> m_isSending;
    QVariantList m_ports;
    Sharing m_sharing;
    QHash<uint, QVariantMap> m_revealed;
    bool m_afterStartup = true;
};
