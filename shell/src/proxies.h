// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QAbstractListModel>
#include <QFileSystemWatcher>
#include <QHash>
#include <QPoint>
#include <QTimer>
#include <QUrl>
#include <QVariantList>

// Desktop icons for the Desktop folder, positions remembered by file name
class Proxies : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countEdited)
    // Widgets: kind, r (from right edge), y, text; same file as icon positions
    Q_PROPERTY(QVariantList widgets READ widgets NOTIFY widgetsEdited)
public:
    enum Role { FileEntry = Qt::UserRole + 1, Label, Icon, Address, Picture, Column, Line };
    Proxies(const QString &folder, const QString &memory, QObject *parent = nullptr);
    int rowCount(const QModelIndex &owner = {}) const override { return owner.isValid() ? 0 : int(m_things.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return rowCount(); }
    QVariantList widgets() const { return m_widgets; }
    Q_INVOKABLE void setWidgets(const QVariantList &newer);
    // Grid capacity; items that do not fit get a temporary spot and return later
    Q_INVOKABLE void setGrid(int column_count, int line_count);
    Q_INVOKABLE void relocate(const QStringList &files, int byColumns, int byRows);
    Q_INVOKABLE void arrangeIcons();
    Q_INVOKABLE void open_up(const QStringList &files);
    Q_INVOKABLE void toTrash(const QStringList &files);
    Q_INVOKABLE void copy(const QStringList &files, bool cutOut);
    Q_INVOKABLE bool clipboardHasFiles() const;
    Q_INVOKABLE void insert();
    Q_INVOKABLE void receive(const QList<QUrl> &addresses, bool shouldRelocate);
    Q_INVOKABLE QString newFolder();
    // Empty = success, otherwise a message for the user
    Q_INVOKABLE QString rename(const QString &file, const QString &newer);
    Q_INVOKABLE void showFolder() const;
    Q_INVOKABLE QUrl address(const QString &file) const { return QUrl::fromLocalFile(m_folder + QLatin1Char('/') + file); }
Q_SIGNALS:
    void countEdited();
    void widgetsEdited();
    void error(const QString &sentence);
private:
    struct Vec { QString file, label, icon; bool picture = false; QPoint spot; };
    void load();
    void arrange();
    void save() const;
    void watchJob(class KJob *work);
    QString m_folder, m_memory;
    QList<Vec> m_things;
    // Where the user put the icon, even if it does not fit now
    QHash<QString, QPoint> m_spots;
    QVariantList m_widgets;
    int m_columnCount = 1, m_lineCount = 1;
    bool m_knownGrid = false;
    QFileSystemWatcher m_watcher;
    QTimer m_again;
};
