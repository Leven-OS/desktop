// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "camera.h"
#include <QObject>
#include <QVariantList>
#include <optional>

// Flathub app permissions, camera users and file history; system apps cannot be restricted
class Privacy : public QObject
{
    Q_OBJECT
    // By type (camera, place, shot, background_mode): list of id, label, icon, allowed
    Q_PROPERTY(QVariantMap grant MEMBER m_grant NOTIFY changed)
    Q_PROPERTY(bool loaded MEMBER m_loaded NOTIFY changed)
    Q_PROPERTY(bool hasCamera READ hasCamera NOTIFY changed)
    Q_PROPERTY(QStringList camera READ camera NOTIFY changed)
    Q_PROPERTY(bool remembering READ remembering NOTIFY changed)
    // Menu search also reads document contents (Baloo)
    Q_PROPERTY(bool readsDocuments READ readsDocuments NOTIFY changed)
    Q_PROPERTY(int fileCount MEMBER m_fileCount NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit Privacy(QObject *parent = nullptr);
    bool remembering() const;
    bool readsDocuments() const;
    bool hasCamera() const { return m_camera.je(); }
    QStringList camera() const { return m_camera.who(); }
    Q_INVOKABLE void compute();
    Q_INVOKABLE void apply(const QString &kind, const QString &app, bool yes);
    Q_INVOKABLE void forget(const QString &kind, const QString &app);
    Q_INVOKABLE void setRemembering(bool yes);
    Q_INVOKABLE void setReading(bool yes);
    Q_INVOKABLE void clearHistory();
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void load();
private:
    void answer(const class QDBusMessage &o);
    Camera m_camera;
    QVariantMap m_grant;
    QString m_error;
    int m_fileCount = 0;
    bool m_loaded = false;
    // Operation running now and what the user wanted meanwhile
    std::optional<bool> m_readingRunning, m_readingLater;
};
