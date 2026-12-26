// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "pairing.h"
#include "bus.h"

using namespace Qt::StringLiterals;

static const Bus::Goal Administrator{u"org.bluez"_s, u"/org/bluez"_s, u"org.bluez.AgentManager1"_s};

void Pairing::write(bool signIn)
{
    auto s = QDBusConnection::systemBus();
    const auto ja = QVariant::fromValue(QDBusObjectPath(QLatin1StringView(PathBar)));
    if (!signIn)
        return Bus::call(this, Administrator, u"UnregisterAgent"_s, {ja});
    s.registerObject(QLatin1StringView(PathBar), this, QDBusConnection::ExportScriptableSlots);
    // Not the default agent, only answers pairing we started
    Bus::call(this, Administrator, u"RegisterAgent"_s, {ja, u"KeyboardDisplay"_s});
}

void Pairing::ask(const QString &question, const QDBusObjectPath &devices, const QString &code, bool waiting)
{
    if (waiting) {
        setDelayedReply(true);
        m_waiting = message();
    }
    m_question = question;
    m_devices = devices.path();
    m_code = code;
    Q_EMIT changed();
}

static QString sixDigits(uint code) { return QString::number(code).rightJustified(6, u'0'); }

QString Pairing::RequestPinCode(const QDBusObjectPath &z) { m_number = false; ask(u"enter"_s, z, {}, true); return {}; }
uint Pairing::RequestPasskey(const QDBusObjectPath &z) { m_number = true; ask(u"enter"_s, z, {}, true); return 0; }
void Pairing::DisplayPinCode(const QDBusObjectPath &z, const QString &code) { ask(u"shouldReveal"_s, z, code, false); }
void Pairing::DisplayPasskey(const QDBusObjectPath &z, uint code, ushort) { ask(u"shouldReveal"_s, z, sixDigits(code), false); }
void Pairing::RequestConfirmation(const QDBusObjectPath &z, uint code) { ask(u"confirmButton"_s, z, sixDigits(code), true); }
void Pairing::RequestAuthorization(const QDBusObjectPath &z) { ask(u"allow"_s, z, {}, true); }
// The user authorizes the service by pairing the device
void Pairing::AuthorizeService(const QDBusObjectPath &, const QString &) {}

void Pairing::Cancel()
{
    end();
    Q_EMIT cancelled();
}

void Pairing::end()
{
    m_waiting = {};
    m_question.clear();
    m_code.clear();
    Q_EMIT changed();
}

void Pairing::yes(const QString &code)
{
    if (m_waiting.type() == QDBusMessage::MethodCallMessage) {
        auto answer = m_question != u"enter"_s ? m_waiting.createReply() : m_number ? m_waiting.createReply(code.toUInt()) : m_waiting.createReply(code);
        QDBusConnection::systemBus().send(answer);
    }
    end();
}

void Pairing::ne()
{
    if (m_waiting.type() == QDBusMessage::MethodCallMessage)
        QDBusConnection::systemBus().send(m_waiting.createErrorReply(u"org.bluez.Error.Rejected"_s, u"Rejected"_s));
    end();
    Q_EMIT cancelled();
}
