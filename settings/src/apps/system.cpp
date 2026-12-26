// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "system.h"
#include "bus.h"
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>

using namespace Qt::StringLiterals;

static QString read(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).trimmed() : QString();
}

// A test works in its own folder and needs no admin
SystemUpdate::SystemUpdate(QObject *parent) : QObject(parent), m_root(qEnvironmentVariable("LEVEN_UPDATES_ROOT"))
{
    m_supported = !m_root.isEmpty() || (read(u"/proc/cmdline"_s).contains("leven.version="_L1) && QFile::exists(u"/usr/lib/leven-updates/leven-updates"_s));
    if (!m_supported)
        return;
    m_watcher.addPath(file({}));
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &SystemUpdate::load);
    load();
}

QString SystemUpdate::file(const QString &name) const { return m_root + "/var/lib/leven-updates/"_L1 + name; }

void SystemUpdate::load()
{
    const QString s = read(file(u"status"_s));
    m_status = s.section(u' ', 0, 0);
    m_reason = s.section(u' ', 1);
    m_count = m_status == "nothing"_L1 ? 0 : int(read(file(u"list"_s)).split(u'\n', Qt::SkipEmptyParts).size());
    const qint64 when = read(file(u"checksum"_s)).toLongLong();
    m_checkedAt = when > 0 ? QDateTime::fromSecsSinceEpoch(when) : QDateTime();
    m_automatically = QFile::exists(m_root + "/etc/" PROJECT_ID "/forUpdate-automatically"_L1);
    const QFileInfo n(file(u"failure"_s));
    m_wasRolledBack = n.exists() && QSettings().value(u"dismissedFailure"_s).toLongLong() != n.lastModified().toSecsSinceEpoch();
    m_notTransferred = QFile::exists(file(u"notTransferred"_s));
    Q_EMIT changed();
}

void SystemUpdate::launch(const QString &program, const QStringList &co, bool *onSuccess)
{
    if (*onSuccess)
        return;
    *onSuccess = true;
    m_hasFailed = false;
    Q_EMIT changed();
    auto *p = new QProcess(this);
    const auto end = [this, p, onSuccess](bool ok) {
        p->deleteLater();
        *onSuccess = false;
        m_hasFailed = !ok;
        load();
    };
    // 126 = user closed the password dialog, not an error
    connect(p, &QProcess::finished, this, [this, end, onSuccess](int code, QProcess::ExitStatus how) { end(onSuccess == &m_isChecking || (how == QProcess::NormalExit && (code == 0 || code == 126))); });
    connect(p, &QProcess::errorOccurred, this, [end](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) end(false); });
    const QString path = m_root + "/usr/lib/leven-updates/"_L1 + program;
    m_root.isEmpty() ? p->start(u"pkexec"_s, QStringList{path} + co) : p->start(path, co);
}

void SystemUpdate::checkNow() { if (m_supported) launch(u"leven-updates-check"_s, {}, &m_isChecking); }
void SystemUpdate::approve(bool yes) { launch(u"leven-updates-approve"_s, {yes ? u"yes"_s : u"ne"_s}, &m_working); }
void SystemUpdate::setAutomatic(bool yes) { launch(u"leven-updates-approve"_s, {yes ? u"automatically"_s : u"notAutomatic"_s}, &m_working); }
void SystemUpdate::reboot()
{
    Bus::call(this, {u"org.kde.Shutdown"_s, u"/Shutdown"_s, u"org.kde.Shutdown"_s}, u"logoutAndReboot"_s, {}, [](const QDBusMessage &) {}, QDBusConnection::sessionBus());
}
void SystemUpdate::closeUp()
{
    QSettings().setValue(u"dismissedFailure"_s, QFileInfo(file(u"failure"_s)).lastModified().toSecsSinceEpoch());
    m_hasFailed = false;
    load();
}
