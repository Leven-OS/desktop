// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <KService>
#include <QAbstractListModel>
#include <QStringList>

class App : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString searchField READ searchField WRITE setSearch NOTIFY searchEdited)
    Q_PROPERTY(QString category READ category WRITE setCategory NOTIFY categoryEdited)
    Q_PROPERTY(QStringList onlyKind READ onlyKind WRITE setOnly NOTIFY onlyEdited)
    Q_PROPERTY(int frequent MEMBER m_frequent NOTIFY frequentEdited)
    Q_PROPERTY(QStringList ids READ ids NOTIFY countEdited)
    Q_PROPERTY(int count READ count NOTIFY countEdited)
public:
    enum Role { Id = Qt::UserRole + 1, Name, Description, Marker, Partition };
    explicit App(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_shown.size(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString searchField() const { return m_searchField; }
    void setSearch(const QString &text);
    QString category() const { return m_category; }
    void setCategory(const QString &category);
    QStringList onlyKind() const { return m_onlyKind; }
    void setOnly(const QStringList &ids);
    QStringList ids() const;
    int count() const { return m_shown.size(); }

    Q_INVOKABLE bool launch(int line);
    // Recomputes most used; called on menu open so the list does not shift while in use
    Q_INVOKABLE void restore() { selection(); }
    // Whole alphabet: letter and the line where it starts, or -1
    Q_INVOKABLE QVariantList letters() const;
    static QString name(const QString &id, const QString &original);
    // KDE program we replace, or a terminal program; hidden in the list, found by search
    static bool inBackground(const KService::Ptr &s);
    static QString group(const QStringList &category);
    static QString letter(const QString &name);
Q_SIGNALS:
    void searchEdited();
    void categoryEdited();
    void onlyEdited();
    void countEdited();
    void frequentEdited();
private:
    void load();
    void selection();
    QList<KService::Ptr> m_everything, m_shown;
    QString m_searchField, m_category;
    QStringList m_onlyKind;
    int m_frequent = 0;
    int m_promoted = 0;
    bool m_chosen = false;
};
