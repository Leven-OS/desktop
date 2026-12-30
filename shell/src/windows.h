// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QCoreApplication>
#include <QJsonObject>
#include <QObject>

// Rules for all windows, run by a small script in KWin that the shell loads and removes
class Windows : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString id MEMBER m_id CONSTANT)
public:
    explicit Windows(const QString &id, QObject *parent = nullptr);
    Q_INVOKABLE void setSpace(int space);
    // Layout bar dimensions for pointer hit testing in the script, "null" = disabled
    Q_INVOKABLE void setBar(const QString &description);
    void setSnapping(bool yes);
    void setNight(bool yes, int temperature = 4000);
    void setMotion(bool limit);
    // Blur strength 1 to 15, shared by all windows in KWin; with 0 our windows handle it
    void setBlur(int strength);
    void detectActive();
    Q_INVOKABLE void place(const QString &window, int tiling, int cast);
    Q_INVOKABLE void release(const QString &window);
    // Moves a window into a free part of the screen, described by the offer
    Q_INVOKABLE void fill(const QString &window, const QString &zone);
    Q_INVOKABLE void hideWindow(const QString &window);
    Q_INVOKABLE void goToDesktop(const QString &id);
    // Raise the window that demands attention within the next second
    void allowToFront();
    void setDecoration();
    void cleanup();
private:
    void upload();
    void proved(const QJsonObject &todo);
    QString name() const { return m_name + QString::number(QCoreApplication::applicationPid()) + u'-' + QString::number(m_order); }
    QString m_id, m_name;
    QString m_toolRow;
    int m_space = -1;
    int m_order = 0;
    int m_todo = 0;
    int m_blurring = 0;
    void turnOnEffect(const QString &name, const QStringList &spots);
    bool m_motion = false;
};
