// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QVariantList>

// One admin password request; only passes the password on. Verifier answers via result()
class Request : public QObject
{
    Q_OBJECT
    // What should happen, system message already in the user's language
    Q_PROPERTY(QString message MEMBER m_message NOTIFY changed)
    // Requesting program, if the system knows it
    Q_PROPERTY(QString program MEMBER m_program NOTIFY changed)
    Q_PROPERTY(QString icon MEMBER m_icon NOTIFY changed)
    // id, name, picture, ja (current user); the user comes first if an admin
    Q_PROPERTY(QVariantList people MEMBER m_people NOTIFY changed)
    Q_PROPERTY(int chosenOne READ chosenOne WRITE selection NOTIFY chosenChanged)
    Q_PROPERTY(QVariantList specifics MEMBER m_specifics NOTIFY changed)
    Q_PROPERTY(bool verifying MEMBER m_verifying NOTIFY changed)
    Q_PROPERTY(int is_bad MEMBER m_isBad NOTIFY changed)
    // The system asks for the PIN and not the password
    Q_PROPERTY(bool pin MEMBER m_pin NOTIFY changed)
public:
    using QObject::QObject;
    void apply(const QString &message, const QString &program, const QString &icon, const QVariantList &people, const QVariantList &specifics);
    int chosenOne() const { return m_chosenOne; }
    void selection(int who);
    Q_INVOKABLE void respond(const QString &secret);
    Q_INVOKABLE void cancel() { Q_EMIT cancelled(); }
    void result(bool matches);
    // A new question ends the waiting for the previous answer
    void asked(bool pin);
Q_SIGNALS:
    void changed();
    void chosenChanged();
    void mismatch();
    void entered(const QString &who, const QString &secret);
    void cancelled();
    void done();
private:
    QString m_message, m_program, m_icon;
    QVariantList m_people, m_specifics;
    int m_chosenOne = 0, m_isBad = 0;
    bool m_verifying = false, m_pin = false;
};
