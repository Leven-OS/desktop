// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "bus.h"
#include <QObject>
#include <QVariantList>

// Language and formats: plasma-localerc for the user, locale1 for the login screen
class Language : public QObject
{
    Q_OBJECT
    // Codes like cs_CZ
    Q_PROPERTY(QString language MEMBER m_language NOTIFY changed)
    Q_PROPERTY(QString formats MEMBER m_formats NOTIFY changed)
    // Individual LC_TIME, LC_NUMERIC, LC_MONETARY, LC_MEASUREMENT, LC_PAPER overrides
    Q_PROPERTY(QVariantMap separateFormats MEMBER m_separateFormats NOTIFY changed)
    Q_PROPERTY(int separateFormatChanges READ separateFormatChanges NOTIFY changed)
    // id, label, description, finished (installed); sorted by name, installed first
    Q_PROPERTY(QVariantList languages MEMBER m_languages NOTIFY listLoaded)
    // Sample date, number and money in the chosen formats
    Q_PROPERTY(QString demo READ demo NOTIFY changed)
    Q_PROPERTY(bool waitingForSignIn READ waitingForSignIn NOTIFY changed)
    Q_PROPERTY(bool systemRunning MEMBER m_systemRunning NOTIFY changed)
    Q_PROPERTY(QString systemLanguage MEMBER m_systemLanguage NOTIFY changed)
    Q_PROPERTY(bool working MEMBER m_working NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
public:
    explicit Language(QObject *parent = nullptr);
    QString demo() const;
    bool waitingForSignIn() const;
    Q_INVOKABLE static QString label(const QString &code);
    Q_INVOKABLE void setLanguage(const QString &code);
    Q_INVOKABLE void setFormats(const QString &code);
    Q_INVOKABLE void setFormatKey(const QString &key, const QString &code);
    Q_INVOKABLE void resetSeparateFormats();
    int separateFormatChanges() const;
    Q_INVOKABLE void setSystem();
    Q_INVOKABLE void closeError() { m_error.clear(); Q_EMIT changed(); }
Q_SIGNALS:
    void changed();
    void listLoaded();
private Q_SLOTS:
    void ready();
    void notReady(const QString &proc);
    void loadSystem();
private:
    void load();
    void prepare(const QString &code, const std::function<void()> &then);
    void save(const QString &language, const QString &formats);
    bool finished(const QString &code) const;
    QString m_language, m_formats, m_systemLanguage, m_error;
    QVariantMap m_separateFormats;
    QVariantList m_languages;
    std::function<void()> m_then;
    bool m_systemRunning = false, m_working = false;
};
