// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "greetd.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QTimer>
#include <cstring>

using namespace Qt::StringLiterals;

Greetd::Greetd(QObject *parent)
    : QObject(parent)
{
    connect(&m_connection, &QLocalSocket::readyRead, this, &Greetd::receive);
    connect(&m_connection, &QLocalSocket::connected, this, &Greetd::following);
    connect(&m_connection, &QLocalSocket::stateChanged, this, [this](QLocalSocket::LocalSocketState s) {
        if (s != QLocalSocket::UnconnectedState || m_status == Launches)
            return;
        m_queue.clear();
        m_data.clear();
        m_waiting = m_opened = false;
        apply(Unreachable);
        // Without a connection nobody can log in, keep retrying
        QTimer::singleShot(2000, this, [this] { if (m_status == Unreachable) open_up(); });
    });
}

void Greetd::attach()
{
    if (m_connection.state() == QLocalSocket::UnconnectedState)
        m_connection.connectToServer(qEnvironmentVariable("GREETD_SOCK"));
}

void Greetd::apply(Status status)
{
    m_status = status;
    Q_EMIT changed();
}

void Greetd::begin(const QString &user_time)
{
    if (m_status == Allowed || m_status == Launches)
        return;
    m_userTime = user_time;
    m_message.clear();
    open_up();
}

void Greetd::open_up()
{
    m_queue.clear();
    m_question.clear();
    m_isSecret = true;
    m_asked = false;
    m_replies = 0;
    if (m_userTime.isEmpty())
        return apply(IdleTime);
    if (m_opened || m_waiting)
        send(Cancel, {{u"type"_s, u"cancel_session"_s}});
    apply(Waiting);
    send(Create, {{u"type"_s, u"create_session"_s}, {u"username"_s, m_userTime}});
}

void Greetd::respond(const QString &text)
{
    if (m_status != Asking)
        return;
    // Skipping the PIN with an empty answer is not an attempt
    if (!text.isEmpty() || !pin())
        ++m_replies;
    m_message.clear();
    apply(Verifying);
    send(Answer, {{u"type"_s, u"post_auth_message_response"_s}, {u"response"_s, text}});
}

void Greetd::launch(const QStringList &command, const QStringList &variables)
{
    if (m_status != Allowed && m_status != WithoutPassword)
        return;
    apply(Launches);
    send(Start, {{u"type"_s, u"start_session"_s}, {u"cmd"_s, QJsonArray::fromStringList(command)}, {u"env"_s, QJsonArray::fromStringList(variables)}});
}

void Greetd::send(Kind kind, QJsonObject body)
{
    m_queue.enqueue({kind, std::move(body)});
    attach();
    following();
}

void Greetd::following()
{
    if (m_waiting || m_queue.isEmpty() || m_connection.state() != QLocalSocket::ConnectedState)
        return;
    const auto z = m_queue.dequeue();
    m_latest = z.kind;
    m_waiting = true;
    if (z.kind == Create)
        m_opened = true;
    QByteArray body = QJsonDocument(z.body).toJson(QJsonDocument::Compact);
    const quint32 len = body.size();
    m_connection.write(reinterpret_cast<const char *>(&len), sizeof len);
    m_connection.write(body);
    m_connection.flush();
    body.fill(0);
}

void Greetd::receive()
{
    m_data += m_connection.readAll();
    quint32 len;
    while (m_data.size() >= qsizetype(sizeof len)) {
        std::memcpy(&len, m_data.constData(), sizeof len);
        if (len > 1024 * 1024)
            return m_connection.abort();
        if (m_data.size() < qsizetype(sizeof len + len))
            return;
        const auto o = QJsonDocument::fromJson(m_data.mid(sizeof len, len)).object();
        m_data.remove(0, sizeof len + len);
        m_waiting = false;
        process(m_latest, o);
        following();
    }
}

void Greetd::process(Kind kind, const QJsonObject &o)
{
    const QString typ = o[u"type"_s].toString();
    if (kind == Cancel) {
        m_opened = false;
        return;
    }
    // The user picked someone else meanwhile, ignore this reply
    if (!m_queue.isEmpty() && m_queue.head().kind == Cancel)
        return;
    if (typ == u"error") {
        const bool secret = o[u"error_type"_s].toString() == u"auth_error";
        if (kind == Start) {
            apply(IdleTime);
            Q_EMIT notLaunched();
        } else {
            if (!secret)
                qWarning() << "greetd:" << o[u"description"_s].toString();
            const bool someoneTried = m_replies > 0 || !m_asked;
            const QString message = m_message;
            if (someoneTried)
                Q_EMIT rejected();
            // An attempt without any question would loop
            if (!m_asked) {
                send(Cancel, {{u"type"_s, u"cancel_session"_s}});
                QTimer::singleShot(3000, this, [this, who = m_userTime] { if (who == m_userTime && m_status == Waiting && !m_waiting) open_up(); });
                return;
            }
            open_up();
            m_message = message;
            Q_EMIT changed();
        }
        return;
    }
    if (typ == u"auth_message") {
        const QString how = o[u"auth_message_type"_s].toString(), text = o[u"auth_message"_s].toString().trimmed();
        if (how == u"secret" || how == u"visible") {
            // The first secret question is the password and we name it, unless it asks for the PIN
            m_isSecret = how == u"secret";
            m_question = m_isSecret && m_replies == 0 && !text.startsWith(u"PIN"_s) ? QString() : text;
            m_asked = true;
            apply(Asking);
        } else {
            m_message = text;
            m_asked = true;
            Q_EMIT changed();
            send(Answer, {{u"type"_s, u"post_auth_message_response"_s}});
        }
        return;
    }
    if (kind == Start) {
        Q_EMIT launched();
        return;
    }
    // A passwordless account passes at once but waits for a click
    apply(m_asked ? Allowed : WithoutPassword);
}
