// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QVariantList>
#include <atomic>
#include <memory>

// Home folder space usage; deletes only trash and thumbnails
class Cleanup : public QObject
{
    Q_OBJECT
    // kind (folder, others, dismissed), label, path, size in bytes or -1 while counting
    Q_PROPERTY(QVariantList folders MEMBER m_folders NOTIFY changed)
    Q_PROPERTY(double trash MEMBER m_trash NOTIFY changed)
    Q_PROPERTY(double previews MEMBER m_previews NOTIFY changed)
    Q_PROPERTY(bool cleaningUp MEMBER m_cleaningUp NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    using Stop = std::shared_ptr<std::atomic_bool>;
    explicit Cleanup(QObject *parent = nullptr) : QObject(parent) {}
    ~Cleanup() override { if (m_stopFlag) *m_stopFlag = true; }
    Q_INVOKABLE void compute();
    Q_INVOKABLE void cease() { if (m_stopFlag) *m_stopFlag = true; }
    Q_INVOKABLE void emptyTrash();
    Q_INVOKABLE void erasePreviews();
    Q_INVOKABLE void open_up(const QString &path);
    Q_INVOKABLE void openTrash();
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
    // Real space used; no links or other disks, hard-linked files counted once
    static qint64 extent(const QStringList &paths, const std::atomic_bool &stop);
    // Empties the folder, links removed as links; does nothing if the folder is a link
    static bool emptyOut(const QString &folder);
Q_SIGNALS:
    void changed();
    void cleanedUp();
private:
    void done(const QString &error);
    QVariantList m_folders;
    double m_trash = -1, m_previews = -1;
    QString m_error;
    Stop m_stopFlag;
    bool m_cleaningUp = false;
};
