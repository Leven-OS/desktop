// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QVariantList>

// Report for a helper: last day's problems without personal data, sent nowhere
class Message : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool isDetecting MEMBER m_isDetecting NOTIFY changed)
    // [label, value]: state and problems
    Q_PROPERTY(QVariantList status MEMBER m_status NOTIFY changed)
    Q_PROPERTY(QVariantList problems MEMBER m_problems NOTIFY changed)
    // The system log could not be read, "no problems" would be a lie
    Q_PROPERTY(bool withoutLog MEMBER m_withoutLog NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
    Q_PROPERTY(QString saved MEMBER m_saved NOTIFY changed)
public:
    using QObject::QObject;
    struct Who { QString home_place, account, name, computer; };
    // Removes name, folders, addresses and networks
    static QString sanitize(QString message, const Who &who);
    struct Problem { QString program, message; int how_many; };
    // Lines of journalctl -o json, identical problems grouped with count, most frequent first
    static QList<Problem> groupEntries(const QByteArray &record, const Who &who);

    Q_INVOKABLE void detect();
    // description = what the user wrote, lines = [{label, lines: [{label, value}]}]
    Q_INVOKABLE static QString text(const QString &description, const QVariantList &partitions);
    Q_INVOKABLE void copyOver(const QString &text) const;
    Q_INVOKABLE void save(const QString &text);
    Q_INVOKABLE void revealFile() const;
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private:
    QVariantList m_status, m_problems;
    bool m_isDetecting = false, m_withoutLog = false;
    QString m_error, m_saved, m_file;
};
