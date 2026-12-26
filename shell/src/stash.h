// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QAbstractListModel>
#include <QDateTime>
#include <QJsonArray>
#include <QUrl>
#include <algorithm>

// Temporary stash: files are linked, texts saved; expires after 7 days unless pinned
class Stash : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countEdited)
    Q_PROPERTY(int textCount READ textCount NOTIFY countEdited)
public:
    enum Role { Label = Qt::UserRole + 1, Description, Address, Text, Picture, Marker, Pinned, Exists };
    explicit Stash(const QString &file, QObject *parent = nullptr);
    int rowCount(const QModelIndex &owner = {}) const override { return owner.isValid() ? 0 : int(m_things.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return int(m_things.size()); }
    int textCount() const { return int(std::ranges::count_if(m_things, [](const Vec &v) { return v.address.isEmpty(); })); }
    // Returns the number added; existing ones just move up
    Q_INVOKABLE int addFiles(const QList<QUrl> &addresses);
    Q_INVOKABLE bool addText(const QString &text);
    Q_INVOKABLE bool keepText(const QString &text);
    Q_INVOKABLE void remove(int line);
    Q_INVOKABLE void pin(int line);
    Q_INVOKABLE void emptyOut();
    Q_INVOKABLE void copy(int line) const;
    Q_INVOKABLE void restore();
    static constexpr int DaysLeft = 7;
    static constexpr int Most = 100;
Q_SIGNALS:
    void countEdited();
private:
    struct Vec { QUrl address; QString text; QDateTime time; bool pinned = false; };
    void insert(const Vec &vec);
    void load();
    void save() const;
    QString m_file;
    QList<Vec> m_things;
};
