// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "request.h"

using namespace Qt::StringLiterals;

void Request::apply(const QString &message, const QString &program, const QString &icon, const QVariantList &people, const QVariantList &specifics)
{
    m_message = message;
    m_program = program;
    m_icon = icon;
    m_people = people;
    m_specifics = specifics;
    m_chosenOne = m_isBad = 0;
    m_verifying = m_pin = false;
    Q_EMIT changed();
    Q_EMIT chosenChanged();
}

void Request::selection(int who)
{
    if (m_verifying || who == m_chosenOne || who < 0 || who >= m_people.size())
        return;
    m_chosenOne = who;
    m_isBad = 0;
    Q_EMIT changed();
    Q_EMIT chosenChanged();
}

void Request::respond(const QString &secret)
{
    if (m_verifying || m_chosenOne >= m_people.size())
        return;
    m_verifying = true;
    Q_EMIT changed();
    Q_EMIT entered(m_people[m_chosenOne].toMap()[u"id"_s].toString(), secret);
}

void Request::result(bool matches)
{
    if (!m_verifying)
        return;
    m_verifying = false;
    if (matches) {
        Q_EMIT done();
        return;
    }
    ++m_isBad;
    Q_EMIT changed();
    Q_EMIT mismatch();
}

void Request::asked(bool pin)
{
    m_pin = pin;
    m_verifying = false;
    Q_EMIT changed();
}
