// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "system.h"
#include "apps.h"
#include <KGlobalAccel>
#include <KGlobalShortcutInfo>
#include <KIO/ApplicationLauncherJob>
#include <KIO/CommandLauncherJob>
#include <KIO/OpenUrlJob>
#include <KService>
#include <KUser>
#include <QAction>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QUrl>

using namespace Qt::StringLiterals;

// Free default keys of replaced KDE programs, keeping the user's own assignments
static void freeFromKde(const QKeySequence &key_cap)
{
    for (const auto &z : KGlobalAccel::globalShortcutsByKey(key_cap))
        if ((z.componentUniqueName().contains(u"spectacle"_s) || z.componentUniqueName().contains(u"dolphin"_s) || z.componentUniqueName().contains(u"emojier"_s) || z.componentUniqueName().contains(u"krunner"_s) || z.uniqueName() == "Walk Through Windows"_L1) && z.defaultKeys().contains(key_cap))
            KGlobalAccel::stealShortcutSystemwide(key_cap);
}

System::System(QObject *parent)
    : QObject(parent)
{
    auto *action = new QAction(this);
    action->setObjectName(u"menu"_s);
    action->setText(tr("Open menu"));
    connect(action, &QAction::triggered, this, &System::toggleMenu);
    // KDE launcher habit: the menu searches as soon as you type
    const QList<QKeySequence> menuKeys{QKeySequence(Qt::Key_Meta), QKeySequence(Qt::ALT | Qt::Key_F1), QKeySequence(Qt::ALT | Qt::Key_F2), QKeySequence(Qt::ALT | Qt::Key_Space), QKeySequence(Qt::Key_Search)};
    for (const auto &k : menuKeys)
        freeFromKde(k);
    KGlobalAccel::setGlobalShortcut(action, menuKeys);

    const auto hotkey = [this](const QString &name, const QString &description, const QKeySequence &key_cap, auto co) {
        auto *a = new QAction(this);
        a->setObjectName(name);
        a->setText(description);
        connect(a, &QAction::triggered, this, co);
        freeFromKde(key_cap);
        KGlobalAccel::setGlobalShortcut(a, QList<QKeySequence>{key_cap});
    };
    // Super+Tab belongs to the overview (kwin/overview), KWin also gives it to the switcher
    freeFromKde(QKeySequence(Qt::META | Qt::Key_Tab));
    hotkey(u"quick"_s, tr("Quick settings"), QKeySequence(Qt::META | Qt::Key_A), [this] { toggleQuickSettings(); });
    hotkey(u"sidebar"_s, tr("Calendar and notifications"), QKeySequence(Qt::META | Qt::Key_N), [this] { toggleSidebar(0); });
    hotkey(u"files"_s, tr("Files"), QKeySequence(Qt::META | Qt::Key_E), [] { (new KIO::OpenUrlJob(QUrl::fromLocalFile(QDir::homePath())))->start(); });
    hotkey(u"settings"_s, tr("Settings"), QKeySequence(Qt::META | Qt::Key_I), [this] { openSettings(); });
    // Super+L belongs to KWin lock, works without the shell and shows our lock screen
    hotkey(u"turnOff"_s, tr("Shut down"), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Delete), [this] { turnOff(); });
    hotkey(u"stash"_s, tr("Clipboard history"), QKeySequence(Qt::META | Qt::Key_V), [this] { toggleClipboard(); });
    hotkey(u"chars"_s, tr("Emoji and characters"), QKeySequence(Qt::META | Qt::Key_Period), [this] { toggleGlyphs(); });
    hotkey(u"louder"_s, tr("Volume up"), QKeySequence(Qt::Key_VolumeUp), [this] { Q_EMIT loudness(5); });
    hotkey(u"quieter"_s, tr("Volume down"), QKeySequence(Qt::Key_VolumeDown), [this] { Q_EMIT loudness(-5); });
    hotkey(u"mutedLook"_s, tr("Mute"), QKeySequence(Qt::Key_VolumeMute), [this] { Q_EMIT loudness(0); });

    hotkey(u"tasks"_s, tr("Task Manager"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Escape), [this] { launch(QStringLiteral(PROJECT_ID ".tasks")); });
    const auto shot = [](const QStringList &how) {
        return [how] {
            auto *job = new KIO::CommandLauncherJob(u"leven-screenshot"_s, how);
            job->setDesktopName(QStringLiteral(PROJECT_ID ".screenshot"));
            job->start();
        };
    };
    hotkey(u"wholeShot"_s, tr("Screenshot of the whole screen"), QKeySequence(Qt::Key_Print), shot({u"--whole"_s}));
    hotkey(u"selectionShot"_s, tr("Screenshot of a selected area"), QKeySequence(Qt::SHIFT | Qt::Key_Print), shot({u"--cutout"_s}));
    hotkey(u"windowShot"_s, tr("Screenshot of the active window"), QKeySequence(Qt::ALT | Qt::Key_Print), shot({u"--window"_s}));

    // Czech and Slovak top rows have letters, KWin sees no digit; „+“ belongs to the zoom
    const QStringList topSeries{{}, u"ĚĽ"_s, u"Š"_s, u"Č"_s, u"ŘŤ"_s, u"Ž"_s, u"Ý"_s, u"Á"_s, u"Í"_s};
    for (int i = 1; i <= 9; ++i) {
        auto *a = new QAction(this);
        a->setObjectName(u"icon%1"_s.arg(i));
        a->setText(tr("App %1 on the panel").arg(i));
        connect(a, &QAction::triggered, this, [this, i] { Q_EMIT panelIcon(i); });
        QList<QKeySequence> keyCaps{QKeySequence(Qt::META | Qt::Key(Qt::Key_0 + i))};
        for (const QChar c : topSeries[i - 1])
            keyCaps << QKeySequence(Qt::META | Qt::Key(c.unicode()));
        KGlobalAccel::setGlobalShortcut(a, keyCaps);
    }

    auto *window = new QAction(this);
    window->setObjectName(u"tiling"_s);
    window->setText(tr("Window layout"));
    connect(window, &QAction::triggered, this, &System::tiling);
    KGlobalAccel::setGlobalShortcut(window, QList<QKeySequence>{QKeySequence(Qt::META | Qt::Key_Z)});
}

QString System::user_time() const
{
    const KUser u;
    const QString whole = u.property(KUser::FullName).toString();
    return whole.isEmpty() ? u.loginName() : whole;
}

QString System::appName(const QString &id, const QString &original) const { return App::name(id, original); }

static void call(QObject *owner, const QString &service, const QString &path, const QString &iface, const QString &method_name)
{
    // Do not wait for the reply, the panel must never freeze
    auto *waiting = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(service, path, iface, method_name)), owner);
    QObject::connect(waiting, &QDBusPendingCallWatcher::finished, owner, [waiting, method_name] {
        const QDBusPendingReply<> answer = *waiting;
        if (answer.isError())
            qWarning("%s selhalo: %s", qUtf8Printable(method_name), qUtf8Printable(answer.error().message()));
        waiting->deleteLater();
    });
}

void System::lock() { call(this, u"org.freedesktop.ScreenSaver"_s, u"/ScreenSaver"_s, u"org.freedesktop.ScreenSaver"_s, u"Lock"_s); }
void System::shutDownViaKde() { call(this, u"org.kde.LogoutPrompt"_s, u"/LogoutPrompt"_s, u"org.kde.LogoutPrompt"_s, u"promptAll"_s); }

QString System::appIcon(const QString &id) const
{
    const auto s = KService::serviceByDesktopName(id);
    return s ? s->icon() : id;
}

void System::launch(const QString &id)
{
    if (const auto s = KService::serviceByDesktopName(id))
        (new KIO::ApplicationLauncherJob(s))->start();
    else
        qWarning("Program %s is not installed", qUtf8Printable(id));
}

void System::openSettings(const QString &page)
{
    if (!page.isEmpty()) {
        auto *job = new KIO::CommandLauncherJob(u"leven-settings"_s, {page});
        job->setDesktopName(QStringLiteral(PROJECT_ID ".settings"));
        job->start();
        return;
    }
    if (const auto s = KService::serviceByDesktopName(QStringLiteral(PROJECT_ID) + u".settings"_s))
        (new KIO::ApplicationLauncherJob(s))->start();
    else
        qWarning("The Settings app is not installed");
}

void System::open_up(const QString &co)
{
    if (co == m_opened)
        return;
    m_opened = co;
    Q_EMIT openedEdited();
}

void System::toggleMenu() { open_up(isMenuOpened() ? QString() : u"menu"_s); }
void System::toggleQuickSettings() { open_up(isQuickSettingsOpen() ? QString() : u"quick"_s); }

void System::toggleGlyphs() { open_up(m_opened == "chars"_L1 ? QString() : u"chars"_s); }

void System::toggleClipboard()
{
    const bool shown = m_opened == "sidebar"_L1 && m_part == 2 && m_clipboard;
    if (shown)
        return open_up({});
    m_clipboard = true;
    Q_EMIT clipboardChanged();
    if (m_part != 2) {
        m_part = 2;
        Q_EMIT sidebarPartChanged();
    }
    open_up(u"sidebar"_s);
}

void System::toggleSidebar(int cast)
{
    const bool same = cast == m_part && !(cast == 2 && m_clipboard);
    if (m_clipboard) {
        m_clipboard = false;
        Q_EMIT clipboardChanged();
    }
    if (!same) {
        m_part = cast;
        Q_EMIT sidebarPartChanged();
    }
    open_up(same && m_opened == "sidebar"_L1 ? QString() : u"sidebar"_s);
}

void System::search(const QString &text)
{
    if (!isMenuOpened())
        toggleMenu();
    Q_EMIT searching(text);
}
