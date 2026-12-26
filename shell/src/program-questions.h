// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDBusAbstractAdaptor>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QPointer>
#include <QVariantMap>
#include <functional>

class PortalRequest;

// Portal questions on behalf of programs (camera, microphone, open with), one at a time
class ProgramQuestions : public QObject
{
    Q_OBJECT
    // Empty = no question; keys headline, text, icon, yes, ne, plus per-type extras
    Q_PROPERTY(QVariantMap ted READ ted NOTIFY changed)
public:
    using QObject::QObject;
    QVariantMap ted() const { return m_queue.isEmpty() ? QVariantMap() : m_queue.first().data; }
    // chosenCount: app id or list of screen sources, ignored for permissions
    Q_INVOKABLE void respond(bool yes, const QString &chosenCount = {});
    // po: custom reply handler, gets 0 yes, 1 no, 2 cancelled by program, and the choice
    void add(const QDBusObjectPath &request, const QVariantMap &data, const QDBusMessage &message, std::function<void(uint, const QString &)> po = {});
    void changeApps(const QString &path, const QStringList &id);
    static void supplementApps(QVariantMap &data, const QStringList &id, const QString &typ);
Q_SIGNALS:
    void changed();
private:
    struct Question { QString path; QVariantMap data; QDBusMessage message; QPointer<PortalRequest> request; std::function<void(uint, const QString &)> po; };
    void seal(int i, uint how, const QString &chosenCount = {});
    QList<Question> m_queue;
};

class AccessPortal : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.Access")
public:
    AccessPortal(QObject *portal, ProgramQuestions &questions) : QDBusAbstractAdaptor(portal), m_questions(questions) {}
public Q_SLOTS:
    uint AccessDialog(const QDBusObjectPath &request, const QString &app, const QString &owner, const QString &headline, const QString &subheading, const QString &text, const QVariantMap &options, const QDBusMessage &message, QVariantMap &result);
private:
    ProgramQuestions &m_questions;
};

class AppPortal : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.AppChooser")
public:
    AppPortal(QObject *portal, ProgramQuestions &questions) : QDBusAbstractAdaptor(portal), m_questions(questions) {}
public Q_SLOTS:
    uint ChooseApplication(const QDBusObjectPath &request, const QString &app, const QString &owner, const QStringList &menu, const QVariantMap &options, const QDBusMessage &message, QVariantMap &result);
    void UpdateChoices(const QDBusObjectPath &request, const QStringList &menu) { m_questions.changeApps(request.path(), menu); }
private:
    ProgramQuestions &m_questions;
};
