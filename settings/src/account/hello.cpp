// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "hello.h"
#include <QDBusConnection>
#include <QFile>
#include <QLocalSocket>
#include <QProcess>
#include <QRandomGenerator>
#include <QtEndian>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace
{
const Bus::Goal Agent{u"io.github.LinuxHello.Agent1"_s, u"/io/github/LinuxHello/Agent1"_s, u"io.github.LinuxHello.Agent1"_s};
}

Hello::Hello(QObject *parent) : QObject(parent), m_root(qEnvironmentVariable("LEVEN_HELLO_ROOT"))
{
    m_installed = QFile::exists(m_root + "/usr/libexec/leven-hello/apply"_L1);
    m_patience.setSingleShot(true);
    m_patience.setInterval(60000);
    connect(&m_patience, &QTimer::timeout, this, [this] { closePrompt(); finish(tr("The PIN service didn't answer.")); });
    QDBusConnection::systemBus().connect(Agent.service, Agent.path, Agent.iface, u"Result"_s, this, SLOT(heard(QString,QString,QString,uint)));
    if (m_installed)
        load();
}

void Hello::load()
{
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p] {
        p->deleteLater();
        const QList<QByteArray> lines = p->readAllStandardOutput().split('\n');
        const auto says = [&lines](const char *key) { return lines.contains(QByteArray(key) + "=yes"); };
        m_chip = says("tpm");
        m_running = says("running");
        m_greeter = says("greeter");
        m_signIn = says("signin");
        m_unlock = says("unlock");
        m_admin = says("admin");
        m_enrolled = says("me");
        // Holds until the service says otherwise
        m_hasPin = m_enrolled;
        m_loaded = true;
        Q_EMIT changed();
        if (m_running)
            readAgent();
    });
    p->start(m_root + "/usr/libexec/leven-hello/apply"_L1, {u"status"_s});
}

void Hello::readAgent()
{
    Bus::call(this, Agent, u"GetPinState"_s, {}, [this](const QDBusMessage &answer) {
        if (Bus::failed(answer) || answer.arguments().isEmpty())
            return;
        m_hasPin = answer.arguments().first().toBool();
        Q_EMIT changed();
    });
    Bus::call(this, Agent, u"GetPinRules"_s, {}, [this](const QDBusMessage &answer) {
        if (Bus::failed(answer) || answer.arguments().isEmpty())
            return;
        m_shortest = answer.arguments().first().toInt();
        Q_EMIT changed();
    });
}

// Runs our helper as administrator; closing the password window stops quietly
void Hello::helper(const QStringList &words, const std::function<void()> &then)
{
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p, then](int code, QProcess::ExitStatus how) {
        p->deleteLater();
        if (how == QProcess::NormalExit && code == 0)
            then();
        else
            finish(code == 126 || code == 127 ? QString() : tr("The setting couldn't be changed."));
    });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        p->deleteLater();
        finish(tr("The setting couldn't be changed."));
    });
    const QString path = m_root + "/usr/libexec/leven-hello/apply"_L1;
    m_root.isEmpty() ? p->start(u"pkexec"_s, QStringList{path} + words) : p->start(path, words);
}

void Hello::setUse(const QString &use, bool on)
{
    if (m_working)
        return;
    m_working = true;
    m_error.clear();
    Q_EMIT changed();
    helper({on ? u"on"_s : u"off"_s, use}, [this] { finish(); });
}

void Hello::save(const QString &current, const QString &pin)
{
    if (m_working)
        return;
    m_working = true;
    m_error.clear();
    Q_EMIT changed();
    const bool change = !current.isEmpty();
    QList<QByteArray> secrets{pin.toUtf8()};
    if (change)
        secrets.prepend(current.toUtf8());
    const auto send = [this, change, secrets] {
        job(change ? u"ChangePin"_s : u"SetPin"_s, secrets, [this] {
            // Only now is there a PIN worth asking this account for
            m_enrolled ? finish() : helper({u"me"_s, u"on"_s}, [this] { finish(); });
        });
    };
    m_running ? send() : helper({u"start"_s}, [this, send] { m_running = true; send(); });
}

void Hello::removePin()
{
    if (m_working)
        return;
    m_working = true;
    m_error.clear();
    Q_EMIT changed();
    // Stop asking first, so that no account is left which a new PIN could be slipped under
    helper({u"me"_s, u"off"_s}, [this] { job(u"Reset"_s, {}, [this] { finish(); }); });
}

void Hello::agent(const QString &member, const QVariantList &values, const std::function<void()> &then)
{
    Bus::call(this, Agent, member, values, [this, then](const QDBusMessage &answer) {
        if (!Bus::failed(answer))
            return then();
        closePrompt();
        finish(tr("The PIN service refused the request."));
    });
}

// One prompt of the service: open, listen, start the job, hand over the PINs, wait for its result
void Hello::job(const QString &member, const QList<QByteArray> &secrets, const std::function<void()> &then)
{
    quint32 noise[8];
    QRandomGenerator::system()->fillRange(noise);
    m_prompt = QString::fromLatin1(QByteArray(reinterpret_cast<const char *>(noise), sizeof noise).toHex());
    m_done = then;
    agent(u"OpenPrompt"_s, {m_prompt, qlonglong(getuid())}, [this, member, secrets] {
        agent(u"Subscribe"_s, {m_prompt}, [this, member, secrets] {
            agent(member, {m_prompt}, [this, secrets] {
                m_patience.start();
                auto next = std::make_shared<std::function<void(int)>>();
                *next = [this, secrets, weak = std::weak_ptr(next)](int i) {
                    const auto self = weak.lock();
                    if (i >= secrets.size() || !self)
                        return;
                    agent(u"ExpectPin"_s, {m_prompt}, [this, secrets, self, i] {
                        if (sendPin(secrets[i]))
                            return (*self)(i + 1);
                        closePrompt();
                        finish(tr("The PIN service didn't accept the PIN."));
                    });
                };
                (*next)(0);
            });
        });
    });
}

// Two bytes of length, the PIN; the answer 0 means taken
bool Hello::sendPin(const QByteArray &pin) const
{
    QLocalSocket socket;
    socket.connectToServer(u"/run/linuxhello/pin.sock"_s);
    if (!socket.waitForConnected(2000) || pin.size() > 0xffff)
        return false;
    QByteArray frame(2, Qt::Uninitialized);
    qToBigEndian(quint16(pin.size()), frame.data());
    frame += pin;
    socket.write(frame);
    const bool sent = socket.waitForBytesWritten(2000) && socket.waitForReadyRead(5000);
    frame.fill('\0');
    return sent && socket.read(1) == QByteArray(1, '\0');
}

void Hello::heard(const QString &prompt, const QString &result, const QString &reason, uint seconds)
{
    if (prompt != m_prompt || m_prompt.isEmpty())
        return;
    closePrompt();
    if (result == "success"_L1) {
        const auto then = std::exchange(m_done, {});
        if (then)
            then();
    } else if (result == "locked-out"_L1) {
        finish(tr("Too many wrong PINs. Try again in %1 min.").arg(qMax(1u, (seconds + 59) / 60)));
    } else if (result == "cancelled"_L1) {
        finish();
    } else if (reason == "not-recognised"_L1) {
        finish(tr("The current PIN is wrong."));
    } else {
        finish(tr("The PIN wasn't accepted. Choose one you haven't used before."));
    }
}

void Hello::closePrompt()
{
    m_patience.stop();
    if (!m_prompt.isEmpty())
        Bus::call(this, Agent, u"ClosePrompt"_s, {std::exchange(m_prompt, {})});
}

void Hello::finish(const QString &error)
{
    m_working = false;
    m_error = error;
    m_done = {};
    Q_EMIT changed();
    load();
}
