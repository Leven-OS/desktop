// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDBusAbstractAdaptor>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QVariantMap>
#include <functional>

class ProgramQuestions;
struct wl_output;
struct zkde_screencast_unstable_v1;
struct zkde_screencast_stream_unstable_v1;

// One stream KWin sends to PipeWire, stops on destruction
class Stream : public QObject
{
    Q_OBJECT
public:
    Stream(zkde_screencast_stream_unstable_v1 *stream, const QVariantMap &description, QObject *parent);
    ~Stream() override;
    uint node = 0;
    bool failed = false;
    QVariantMap description;
Q_SIGNALS:
    void decided();
    void finished();
private:
    zkde_screencast_stream_unstable_v1 *m_stream;
};

class ScreenSession : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.Session")
    Q_PROPERTY(uint version READ version CONSTANT SCRIPTABLE true)
public:
    ScreenSession(const QString &path, QObject *parent) : QObject(parent), path(path) {}
    uint version() const { return 1; }
    const QString path;
    QString who;
    uint kinds = 1, indicator = 1;
    bool more = false;
    QList<Stream *> streams;
public Q_SLOTS:
    Q_SCRIPTABLE void Close() { Q_EMIT end(); }
Q_SIGNALS:
    Q_SCRIPTABLE void Closed();
    void end();
};

class Picture : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList who READ who NOTIFY changed)
public:
    Picture(ProgramQuestions &questions, QObject *parent = nullptr) : QObject(parent), m_questions(questions) {}
    ~Picture() override;
    QStringList who() const;
    Q_INVOKABLE void terminate();
    bool establish(const QString &path);
    ScreenSession *session(const QString &path) const;
    void begin(ScreenSession *session, const QDBusObjectPath &request, const QString &app, const QDBusMessage &message);
Q_SIGNALS:
    void changed();
private:
    void closeUp(ScreenSession *session, bool report);
    void release(ScreenSession *session, const QString &chosenCount, const QDBusMessage &message);
    bool attach();
    ProgramQuestions &m_questions;
    QList<ScreenSession *> m_session;
    zkde_screencast_unstable_v1 *m_kwin = nullptr;
};

class ScreenPortal : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.ScreenCast")
    Q_PROPERTY(uint AvailableSourceTypes READ kinds CONSTANT)
    Q_PROPERTY(uint AvailableCursorModes READ cursorModes CONSTANT)
    Q_PROPERTY(uint version READ version CONSTANT)
public:
    ScreenPortal(QObject *portal, Picture &image);
    uint kinds() const { return 1 | 2; }
    uint cursorModes() const { return 1 | 2 | 4; }
    // Version 4 would allow remembering the choice, not supported
    uint version() const { return 3; }
public Q_SLOTS:
    uint CreateSession(const QDBusObjectPath &request, const QDBusObjectPath &session, const QString &app, const QVariantMap &options, QVariantMap &result);
    uint SelectSources(const QDBusObjectPath &request, const QDBusObjectPath &session, const QString &app, const QVariantMap &options, QVariantMap &result);
    uint Start(const QDBusObjectPath &request, const QDBusObjectPath &session, const QString &app, const QString &owner, const QVariantMap &options, const QDBusMessage &message, QVariantMap &result);
private:
    Picture &m_image;
};
