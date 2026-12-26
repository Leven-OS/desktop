// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDateTime>
#include <QObject>
#include <QSocketNotifier>
#include <cerrno>
#include <sys/timerfd.h>
#include <unistd.h>

// Clock time, wakes once a minute, also after suspend and clock changes
class Minutes : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QDateTime ted READ ted NOTIFY changed)
public:
    explicit Minutes(QObject *parent = nullptr) : QObject(parent), m_fd(timerfd_create(CLOCK_REALTIME, TFD_CLOEXEC | TFD_NONBLOCK)), m_bell(m_fd, QSocketNotifier::Read)
    {
        connect(&m_bell, &QSocketNotifier::activated, this, [this] {
            quint64 n;
            // A clock change gives ECANCELED, also a reason to reread
            if (read(m_fd, &n, sizeof n) < 0 && errno == EAGAIN)
                return;
            windUp();
            Q_EMIT changed();
        });
        windUp();
    }
    ~Minutes() override { close(m_fd); }
    QDateTime ted() const { return m_now; }
    void setSeconds(bool yes)
    {
        if (std::exchange(m_seconds, yes) != yes) {
            windUp();
            Q_EMIT changed();
        }
    }
Q_SIGNALS:
    void changed();
private:
    void windUp()
    {
        m_now = QDateTime::currentDateTime();
        const time_t step = m_seconds ? 1 : 60;
        itimerspec when{};
        when.it_value.tv_sec = (m_now.toSecsSinceEpoch() / step + 1) * step;
        timerfd_settime(m_fd, TFD_TIMER_ABSTIME | TFD_TIMER_CANCEL_ON_SET, &when, nullptr);
    }
    int m_fd;
    QSocketNotifier m_bell;
    QDateTime m_now;
    bool m_seconds = false;
};
