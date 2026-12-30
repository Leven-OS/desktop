// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "connection.h"
#include <KPluginMetaData>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QProcess>
#include <QQuickWindow>
#include <QSet>
#include <QStandardPaths>
#include <pwd.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

// Only vetted KDE modules that do not conflict with Leven OS shell or look
static const QSet<QString> AllowedKdeModules = {
    u"kcm_kwinoptions"_s, u"kcm_kwinrules"_s, u"kcm_krdpserver"_s,
    u"kcm_tablet"_s, u"kcm_touchscreen"_s, u"kcm_gamecontroller"_s,
    u"kcm_kwin_virtualdesktops"_s, u"kcm_desktoppaths"_s,
    u"kcmspellchecking"_s, u"kcm_kwinxwayland"_s, u"kcm_pulseaudio"_s,
};

bool Connection::signIn(const QString &page)
{
    m_page = page;
    auto bus = QDBusConnection::sessionBus();
    // Object before name, or a second launch could find nothing there
    bus.registerObject(u"/Settings"_s, QStringLiteral(PROJECT_ID ".Settings"), this, QDBusConnection::ExportScriptableSlots);
    if (bus.registerService(QStringLiteral(PROJECT_ID ".Settings")))
        return true;
    auto m = QDBusMessage::createMethodCall(QStringLiteral(PROJECT_ID ".Settings"), u"/Settings"_s, QStringLiteral(PROJECT_ID ".Settings"), u"reveal"_s);
    m.setArguments({qEnvironmentVariable("XDG_ACTIVATION_TOKEN"), page});
    // If the call fails (no bus), rather open another window than none
    return bus.call(m, QDBus::Block, 2000).type() == QDBusMessage::ErrorMessage;
}

void Connection::reveal(const QString &grant, const QString &page)
{
    if (!m_window)
        return;
    if (!page.isEmpty()) {
        m_page = page;
        Q_EMIT pageChanged();
    }
    if (!grant.isEmpty())
        qputenv("XDG_ACTIVATION_TOKEN", grant.toUtf8());
    m_window->show();
    m_window->requestActivate();
}

bool Connection::hasKdeModule(const QString &id) const
{
    if (!AllowedKdeModules.contains(id) || QStandardPaths::findExecutable(u"kcmshell6"_s).isEmpty())
        return false;
    return KPluginMetaData::findPluginById(u"plasma/kcms/systemsettings"_s, id).isValid()
        || KPluginMetaData::findPluginById(u"plasma/kcms/systemsettings_qwidgets"_s, id).isValid();
}

QString Connection::name() const
{
    const passwd *p = getpwuid(getuid());
    if (!p)
        return {};
    // Full name is the first comma-separated field
    const QString whole = QString::fromLocal8Bit(p->pw_gecos).section(u',', 0, 0).trimmed();
    return whole.isEmpty() ? QString::fromLocal8Bit(p->pw_name) : whole;
}

void Connection::openKdeModule(const QString &id) const
{
    if (!hasKdeModule(id))
        return;
    QProcess::startDetached(QStandardPaths::findExecutable(u"kcmshell6"_s), {id});
}
