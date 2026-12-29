// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QJsonObject>
#include <QLocalSocket>
#include <QQueue>

class Greetd : public QObject
{
    Q_OBJECT
    Q_PROPERTY(Status status READ status NOTIFY changed)
    Q_PROPERTY(QString question READ question NOTIFY changed)
    Q_PROPERTY(bool isSecret READ isSecret NOTIFY changed)
    Q_PROPERTY(bool pin READ pin NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
public:
    enum Status { IdleTime, Waiting, Asking, Verifying, WithoutPassword, Allowed, Launches, Unreachable };
    Q_ENUM(Status)
    explicit Greetd(QObject *parent = nullptr);
    Status status() const { return m_status; }
    QString question() const { return m_question; }
    bool isSecret() const { return m_isSecret; }
    bool pin() const { return m_question.startsWith(QLatin1String("PIN")); }
    QString message() const { return m_message; }
    Q_INVOKABLE void begin(const QString &user_time);
    Q_INVOKABLE void respond(const QString &text);
    Q_INVOKABLE void launch(const QStringList &command, const QStringList &variables);
Q_SIGNALS:
    void changed();
    void rejected();
    void notLaunched();
    void launched();
private:
    enum Kind { Create, Answer, Cancel, Start };
    struct Request { Kind kind; QJsonObject body; };
    void attach();
    void send(Kind kind, QJsonObject body);
    void following();
    void receive();
    void process(Kind kind, const QJsonObject &o);
    void apply(Status status);
    void open_up();
    QLocalSocket m_connection;
    QQueue<Request> m_queue;
    bool m_waiting = false, m_opened = false, m_isSecret = true, m_asked = false;
    Kind m_latest = Cancel;
    Status m_status = IdleTime;
    QByteArray m_data;
    QString m_userTime, m_question, m_message;
    int m_replies = 0;
};
