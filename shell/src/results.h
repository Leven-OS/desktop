// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "apps.h"
#include <QThreadPool>
#include <QTimer>
#include <atomic>
#include <memory>

// Menu results: apps, settings, home files (name, then Baloo content), calculator
class Results : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(App *app READ app WRITE setApps NOTIFY appsEdited)
    Q_PROPERTY(bool working READ working NOTIFY workingEdited)
public:
    enum Kind { Program, Choice, Count, FileEntry, Contents };
    enum Role { KindRole = App::Partition + 1 };
    struct Entry { Kind kind; QString ident, name, description, marker; };
    // Names of everything in home, kept briefly after the menu closes
    struct List {
        struct Name { int folder; bool isFolder; QString name; };
        QStringList folders;
        QList<int> depths;
        QList<Name> names;
    };
    explicit Results(QObject *parent = nullptr);
    ~Results() override;
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    App *app() const { return m_app; }
    void setApps(App *a);
    bool working() const { return m_working; }

    Q_INVOKABLE void prepare();
    Q_INVOKABLE bool launch(int line);
    Q_INVOKABLE void openFolder(const QString &path);

    static List walk(const QString &root, int most = 150000);
    // Name match score, lower is better, -1 none
    static int matching(const QStringList &words, const QString &name);
    static QStringList find(const List &s, const QString &query, int most);
    // Documents containing all words; empty without Baloo
    static QStringList findContents(const QString &query, int most);
    void loadOptions(const QByteArray &json);
Q_SIGNALS:
    void appsEdited();
    void workingEdited();
private:
    void again();
    void searchFiles();
    void setWorking(bool yes);
    Entry file(const QString &path, Kind kind) const;
    int ofPrograms() const;
    struct OptionItem { QString page, label, words, kde; };
    App *m_app = nullptr;
    QList<OptionItem> m_choices;
    QList<Entry> m_following;
    std::shared_ptr<const List> m_list;
    qint64 m_loaded = 0;
    bool m_loading = false, m_optionsWanted = false, m_working = false;
    std::atomic<int> m_order = 0;
    QTimer m_cleanup;
    // Last member: destruction waits for pending work first
    QThreadPool m_backgroundMode;
};
