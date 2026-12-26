// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QAbstractListModel>
#include <QTimer>

struct wl_registry;
struct org_kde_kwin_fake_input;

// Emoji and symbols from the Plasma dictionary, in memory only while the picker is open
class Chars : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString searchField MEMBER m_searchField WRITE setSearching NOTIFY changed)
    // 0 recent, 1 people, 2 nature, 3 food, 4 travel, 5 activities, 6 objects, 7 symbols, 8 characters
    Q_PROPERTY(int group MEMBER m_group WRITE setGroup NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(bool hasLatest READ hasLatest NOTIFY changed)
public:
    enum Role { Character = Qt::UserRole + 1, Label, IsColorful };
    explicit Chars(const QString &file, QObject *parent = nullptr);
    ~Chars() override;
    int rowCount(const QModelIndex &owner = {}) const override { return owner.isValid() ? 0 : int(m_shown.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override { return {{Character, "character"}, {Label, "label"}, {IsColorful, "isColorful"}}; }
    int count() const { return int(m_shown.size()); }
    bool hasLatest() const { return !m_lastTime.isEmpty(); }
    void setSearching(const QString &text);
    void setGroup(int group);
    Q_INVOKABLE void open_up();
    Q_INVOKABLE void closeUp();
    Q_INVOKABLE void selection(int line);
    Q_INVOKABLE void send();
    static constexpr int LastTime = 27;
Q_SIGNALS:
    void changed();
private:
    struct Vec { QString character, label; QStringList words; int group; };
    void load();
    void align();
    void textLabel(const QString &text);
    bool attach();
    QString m_file, m_searchField, m_waiting;
    QList<Vec> m_everything;
    QList<int> m_shown;
    QStringList m_lastTime;
    int m_group = 0;
    QTimer m_release;
    wl_registry *m_registry = nullptr;
    org_kde_kwin_fake_input *m_input = nullptr;
    uint m_version = 0;
};
