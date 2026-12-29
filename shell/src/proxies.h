// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QAbstractListModel>
#include <QFileSystemWatcher>
#include <QHash>
#include <QPoint>
#include <QRect>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <QVariantList>

// Desktop icons for the Desktop folder, positions remembered by file name
class Proxies : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countEdited)
    // Widgets on the icon grid: kind, column, line, columns, lines, text
    Q_PROPERTY(QVariantList widgets READ widgets NOTIFY widgetsEdited)
public:
    enum Role { FileEntry = Qt::UserRole + 1, Label, Icon, Address, Picture, Column, Line };
    Proxies(const QString &folder, const QString &memory, QObject *parent = nullptr);
    int rowCount(const QModelIndex &owner = {}) const override { return owner.isValid() ? 0 : int(m_things.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return rowCount(); }
    QVariantList widgets() const;
    // False when no free block of cells is left
    Q_INVOKABLE bool addWidget(const QString &kind);
    Q_INVOKABLE void removeWidget(int i);
    Q_INVOKABLE void moveWidget(int i, int column, int line);
    Q_INVOKABLE void setNote(int i, const QString &text);
    // Where a widget dragged to the given cell would land
    Q_INVOKABLE QRect widgetPlace(int i, int column, int line) const;
    // Grid capacity; items that do not fit get a temporary spot and return later
    Q_INVOKABLE void setGrid(int column_count, int line_count);
    Q_INVOKABLE void relocate(const QStringList &files, int byColumns, int byRows);
    Q_INVOKABLE void arrangeIcons();
    Q_INVOKABLE void open_up(const QStringList &files);
    Q_INVOKABLE void toTrash(const QStringList &files);
    Q_INVOKABLE void copy(const QStringList &files, bool cutOut);
    Q_INVOKABLE bool clipboardHasFiles() const;
    Q_INVOKABLE void insert();
    // column and line: where the user dropped them, -1 for the first free cell
    Q_INVOKABLE void receive(const QList<QUrl> &addresses, bool shouldRelocate, int column = -1, int line = -1);
    // Drop from outside: same disk moves, another copies, Ctrl copies, Shift moves
    Q_INVOKABLE void dropped(const QList<QUrl> &addresses, bool mayMove, int column, int line);
    // Drop onto a folder or a program shortcut; false when the icon takes nothing
    Q_INVOKABLE bool dropOnto(const QList<QUrl> &addresses, const QString &file, bool mayMove);
    Q_INVOKABLE bool takes(const QString &file) const;
    Q_INVOKABLE bool addShortcut(const QString &program, int column = -1, int line = -1);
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
    // right: columns between the widget and the right edge, so widgets stay at the right
    struct Block { QString kind, text; int right = 0, line = 0; QRect area; };
    static QSize span(const QString &kind);
    QRect freeBlock(const QSize &size, const QPoint &goal, const QSet<QPoint> &taken) const;
    QSet<QPoint> widgetCells(int except = -1) const;
    QSet<QPoint> occupied() const;
    void place(const QString &file, const QPoint &goal);
    bool relocates(const QList<QUrl> &addresses, const QString &destination, bool mayMove) const;
    void load();
    void arrange();
    void save() const;
    void watchJob(class KJob *work);
    QString m_folder, m_memory;
    QList<Vec> m_things;
    // Where the user put the icon, even if it does not fit now
    QHash<QString, QPoint> m_spots;
    QList<Block> m_widgets;
    // Cell of the latest drop, taken by files that appear from it
    QPoint m_dropSpot{-1, -1};
    int m_columnCount = 1, m_lineCount = 1;
    bool m_knownGrid = false;
    QFileSystemWatcher m_watcher;
    QTimer m_again;
};
