// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// Admin password agent, runs without GUI; the window is a separate program. Password only piped
#include <polkitqt1-agent-listener.h>
#include <polkitqt1-agent-session.h>
#include <polkitqt1-details.h>
#include <polkitqt1-subject.h>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QProcess>

using namespace Qt::StringLiterals;
namespace P = PolkitQt1;

class Agent : public P::Agent::Listener
{
    Q_OBJECT
public:
    explicit Agent(QObject *parent) : Listener(parent)
    {
        m_window.setProgram(QStringLiteral(WINDOW));
        m_window.setProcessChannelMode(QProcess::ForwardedErrorChannel);
        connect(&m_window, &QProcess::readyReadStandardOutput, this, &Agent::answer);
        // A closed or crashed window means no
        connect(&m_window, &QProcess::finished, this, [this] { complete(false); });
        connect(&m_window, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) complete(false); });
    }
public Q_SLOTS:
    void initiateAuthentication(const QString &action, const QString &message, const QString &icon, const P::Details &specifics, const QString &cookie,
                                const P::Identity::List &people, P::Agent::AsyncResult *result) override
    {
        if (m_result || m_window.state() != QProcess::NotRunning || people.isEmpty()) {
            result->setError(u"busy"_s);
            result->setCompleted();
            return;
        }
        m_result = result;
        m_cookie = cookie;
        m_people = people;
        QJsonArray names;
        for (const auto &c : people)
            names << c.toString().section(u':', 1);
        m_window.start();
        send({{u"message"_s, message}, {u"icon"_s, icon}, {u"action"_s, action}, {u"pid"_s, specifics.lookup(u"polkit.caller-pid"_s)},
               {u"command"_s, specifics.lookup(u"command_line"_s)}, {u"people"_s, names}});
        // Fingerprint may succeed without typing, so verification starts right away
        begin(0);
    }
    bool initiateAuthenticationFinish() override { return true; }
    void cancelAuthentication() override { complete(false); }
private:
    void send(const QJsonObject &o) { m_window.write(QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n'); }
    void begin(int who)
    {
        if (m_authSession) {
            m_authSession->disconnect(this);
            m_authSession->cancel();
            m_authSession->deleteLater();
        }
        m_who = who;
        m_waiting = false;
        m_authSession = new P::Agent::Session(m_people[who], m_cookie, m_result, this);
        connect(m_authSession, &P::Agent::Session::request, this, [this](const QString &question, bool) {
            m_waiting = true;
            const bool pin = question.startsWith(u"PIN"_s);
            // Typed before the question arrived it was meant as a password, not a PIN
            if (pin && m_hasPassword && !m_secret.isEmpty())
                m_hasPassword = false;
            if (!m_hasPassword)
                send({{u"pin"_s, pin}});
            handOver();
        });
        connect(m_authSession, &P::Agent::Session::completed, this, [this](bool yes) {
            m_authSession->deleteLater();
            m_authSession = nullptr;
            m_waiting = false;
            if (yes) {
                send({{u"yes"_s, true}});
                complete(true);
            } else if (m_hasAttempted) {
                m_hasAttempted = false;
                send({{u"yes"_s, false}});
                begin(m_who);
            }
            // No password means only the fingerprint ended; a new session starts when the user types
        });
        m_authSession->initiate();
    }
    void handOver()
    {
        if (!m_waiting || !m_hasPassword)
            return;
        m_waiting = m_hasPassword = false;
        // An empty answer only skips the PIN
        m_hasAttempted = !m_secret.isEmpty();
        m_authSession->setResponse(m_secret);
        m_secret.fill(u'\0');
        m_secret.clear();
    }
    void answer()
    {
        while (m_window.canReadLine()) {
            const auto o = QJsonDocument::fromJson(m_window.readLine()).object();
            if (!m_result)
                return;
            const int who = o[u"who"_s].toInt(-1);
            if (who < 0 || who >= m_people.size())
                continue;
            if (who != m_who || !m_authSession)
                begin(who);
            if (o.contains(u"secret"_s)) {
                m_secret = o[u"secret"_s].toString();
                m_hasPassword = true;
                handOver();
            }
        }
    }
    void complete(bool yes)
    {
        if (!m_result)
            return;
        auto *v = std::exchange(m_result, nullptr);
        if (m_authSession) {
            m_authSession->disconnect(this);
            m_authSession->cancel();
            m_authSession->deleteLater();
            m_authSession = nullptr;
        }
        m_hasPassword = m_hasAttempted = m_waiting = false;
        m_secret.clear();
        if (!yes)
            v->setError(u"cancelled"_s);
        v->setCompleted();
        // After approval the window closes itself
        if (!yes && m_window.state() != QProcess::NotRunning)
            m_window.terminate();
    }
    QProcess m_window;
    P::Agent::AsyncResult *m_result = nullptr;
    QPointer<P::Agent::Session> m_authSession;
    P::Identity::List m_people;
    QString m_cookie, m_secret;
    int m_who = 0;
    bool m_waiting = false, m_hasPassword = false, m_hasAttempted = false;
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    Agent agent(&app);
    if (!agent.registerListener(P::UnixSessionSubject(getpid()), u"/org/levenos/Verification"_s)) {
        qCritical("Someone else already handles admin password requests");
        return 1;
    }
    return app.exec();
}
#include "agent.moc"
