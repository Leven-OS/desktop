// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>

class QQuickWindow;

// System glue: a second launch shows the open window, and opening Plasma settings
class Connection : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString page READ page NOTIFY pageChanged)
    Q_PROPERTY(bool hasAdvanced READ hasAdvanced CONSTANT)
    Q_PROPERTY(QString name READ name CONSTANT)
public:
    using QObject::QObject;
    // Returns false if Settings is already running; that one is told to show up
    bool signIn(const QString &page);
    void setWindow(QQuickWindow *window) { m_window = window; }
    bool hasAdvanced() const;
    QString name() const;
    QString page() const { return m_page; }
    Q_INVOKABLE void openAdvanced();
public Q_SLOTS:
    Q_SCRIPTABLE void reveal(const QString &grant, const QString &page);
Q_SIGNALS:
    void pageChanged();
private:
    QQuickWindow *m_window = nullptr;
    QString m_page;
};
