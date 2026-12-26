// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QAbstractListModel>
#include <QDateTime>
#include <QMap>
#include <QSize>
#include <QTimer>

class QMimeData;

// Clipboard kept after the source app closes; optional in-memory history, no passwords
class ClipboardStore : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countEdited)
public:
    enum Role { Label = Qt::UserRole + 1, Description, Address, Text, Picture, Marker, Pinned, Exists };
    explicit ClipboardStore(const QString &folder, QObject *parent = nullptr);
    ~ClipboardStore() override;
    int rowCount(const QModelIndex &owner = {}) const override { return owner.isValid() ? 0 : int(m_things.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return int(m_things.size()); }
    void track();
    void setHistory(bool yes);
    // Takes the clipboard; returns what to restore if it was emptied by an app exiting
    QMimeData *receive(const QMimeData *data);
    Q_INVOKABLE void copy(int line);
    Q_INVOKABLE void remove(int line);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void restore() { prune(QDateTime::currentDateTimeUtc()); }
    void prune(const QDateTime &ted);
    static constexpr int Hours = 24;
    static constexpr int Most = 50;
    static constexpr qsizetype MaxText = 1 << 20;
    static constexpr qsizetype MaxPicture = 32 << 20;
    static constexpr qsizetype MaxTotal = 128 << 20;
Q_SIGNALS:
    void countEdited();
private:
    struct Vec { QString text; QString picture; QByteArray fingerprint; qsizetype extent = 0; QSize size; QDateTime time; };
    void insert(Vec vec, const QByteArray &picture);
    void discard(int line);
    void change();
    QString m_folder;
    QList<Vec> m_things;
    QMap<QString, QByteArray> m_latest;
    QTimer m_waitFor;
    QTimer m_cleanup;
    int m_number = 0;
    bool m_history = false;
};
