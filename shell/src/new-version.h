// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QFileSystemWatcher>
#include <QObject>

// System update notices: ready or rolled back, each once
class NewVersion : public QObject
{
    Q_OBJECT
public:
    explicit NewVersion(QObject *parent = nullptr);
private Q_SLOTS:
    void action(uint notification, const QString &key);
private:
    void takeLook();
    void notify(const QString &headline, const QString &text);
    QString m_folder;
    QFileSystemWatcher m_watcher;
    uint m_notification = 0;
};
