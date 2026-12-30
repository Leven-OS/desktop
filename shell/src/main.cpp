// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "power-modes.h"
#include "backlight.h"
#include "for-look.h"
#include "chars.h"
#include "by-clock.h"
#include "progresses.h"
#include "ringing.h"
#include "receiving.h"
#include "file-manager.h"
#include "reminders.h"
#include "apps.h"
#include "app-colors.h"
#include "office.h"
#include "notice.h"
#include "minutes.h"
#include "image.h"
#include "program-questions.h"
#include "portal.h"
#include "drives.h"
#include "camera.h"
#include "settings.h"
#include <KIO/OpenUrlJob>
#include <KSycoca>
#include <QFile>
#include "windows.h"
#include "tray-icons.h"
#include "proxies.h"
#include "output-order.h"
#include "stash.h"
#include "clipboard.h"
#include "window.h"
#include "system.h"
#include "property-value.h"
#include "results.h"
#include "design.h"
#include "backup.h"
#include "new-version.h"
#include <QDBusConnection>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QScreen>
#include <QStandardPaths>
#include <QTimer>

using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    QQuickWindow::setDefaultAlphaBuffer(true);
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral(PROJECT_ID));
    app.setDesktopFileName(QStringLiteral(PROJECT_ID) + u".shell"_s);
    app.setQuitOnLastWindowClosed(false);
    // The notification library allows receiving only in programs that opt in
    app.setProperty("_plasma_dbus_master", true);

    if (!QDBusConnection::sessionBus().registerService(QStringLiteral(PROJECT_ID ".Shell"))) {
        qWarning("Shell is already running, exiting");
        return 0;
    }

    Settings *settings = Design::prepare(app, "shell");
    new ForLook(settings, &app);
    System system;
    Frame window;
    qmlRegisterType<App>("Shell.Core", 1, 0, "App");
    qmlRegisterType<Results>("Shell.Core", 1, 0, "Results");
    qmlRegisterType<PropertyValue>("Shell.Core", 1, 0, "PropertyValue");
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Computer", &system);
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Frame", &window);

    Stash stashed(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/"_s + QStringLiteral(PROJECT_ID) + u"/stash.json"_s);
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Stashed", &stashed);
    ClipboardStore clipboard(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + u"/" PROJECT_ID ""_s);
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Clipboards", &clipboard);
    clipboard.setHistory(settings->clipboardHistory());
    QObject::connect(settings, &Settings::changed, &clipboard, [&] { clipboard.setHistory(settings->clipboardHistory()); });
    clipboard.track();

    Chars chars(QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + u"/" PROJECT_ID "/chars.json"_s);
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Chars", &chars);

    Proxies proxies(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation), QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + u"/"_s + QStringLiteral(PROJECT_ID) + u"/area.json"_s);
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Icons", &proxies);
    const auto *wayland = app.nativeInterface<QNativeInterface::QWaylandApplication>();
    OutputOrder outputs(wayland ? wayland->display() : nullptr);
    const auto takeMain = [&proxies, &app](const QString &name) { proxies.setMainScreen(!name.isEmpty() ? name : app.primaryScreen() ? app.primaryScreen()->name() : QString()); };
    takeMain(outputs.main());
    QObject::connect(&outputs, &OutputOrder::changed, &proxies, takeMain);
    Watcher watcher;
    TrayIcons trayIcons;
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "RunningJobs", &trayIcons);

    Progresses progresses;
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Progresses", &progresses);
    DailyCheck daily;
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Daily", &daily);

    Drives drives(true);
    const auto followArrival = [&] { drives.setArrival(settings->driveAction()); };
    followArrival();
    QObject::connect(settings, &Settings::changed, &drives, followArrival);
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Drives", &drives);
    QObject::connect(&drives, &Drives::ready, &app, [](const QByteArray &path) { (new KIO::OpenUrlJob(QUrl::fromLocalFile(QFile::decodeName(path))))->start(); });

    Backups backup(&drives);
    NewVersion newVersion;
    Ringing ringing(Alarms::requestPath(), Alarms::statusPath(), true);
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Ringing", &ringing);
    Reminders reminders(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/" PROJECT_ID "/calendar"_s, QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + u"/" PROJECT_ID "/reminders.json"_s);
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Reminders", &reminders);
    reminders.setDoNotDisturb(settings->doNotDisturb());
    QObject::connect(settings, &Settings::changed, &reminders, [&] { reminders.setDoNotDisturb(settings->doNotDisturb()); });
    FileManager fileManager;
    Receiving receiving;
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Sharing", receiving.sharing());
    PowerModes powerModes;
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "PowerModes", &powerModes);
    Backlight backlight;
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Backlight", &backlight);
    Camera camera;
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Camera", &camera);

    Windows windows(QStringLiteral(PROJECT_ID));
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Windows", &windows);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &windows, &Windows::cleanup);
    QObject::connect(&trayIcons, &TrayIcons::withoutActivationToken, &windows, &Windows::allowToFront);

    Minutes minutes;
    minutes.setSeconds(settings->clockSeconds());
    QObject::connect(settings, &Settings::changed, &minutes, [&] { minutes.setSeconds(settings->clockSeconds()); });
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Minutes", &minutes);
    Notice notice;
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Notice", &notice);
    ProgramQuestions questions;
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "ProgramQuestions", &questions);
    Picture image(questions);
    qmlRegisterSingletonInstance("Shell.Core", 1, 0, "Picture", &image);
    Portal portal(*settings, questions, image);
    const auto handOver = [&] {
        portal.restore();
        windows.setBlur(settings->blurring());
        windows.setSnapping(settings->snapping());
        windows.setNight(settings->nightMode(), settings->nightTemperature());
        windows.setMotion(settings->reduceMotion());
        AppColors::handOver(*settings);
    };
    QObject::connect(settings, &Settings::changed, &windows, handOver);
    handOver();
    ByClock quietSchedule(*settings, u"doNotDisturb"_s, u"doNotDisturb"_s, false);
    ByClock nightSchedule(*settings, u"night"_s, u"nightMode"_s, false);
    ByClock themeSchedule(*settings, u"theme"_s, u"dark"_s, true);
    windows.setDecoration();
    QObject::connect(KSycoca::self(), &KSycoca::databaseChanged, &system, [] { Office::prepare(); });
    Office::prepare();
    QObject::connect(&system, &System::wantsTiling, &windows, &Windows::detectActive);

    QQmlApplicationEngine engine;
    engine.addImportPath(u"qrc:/"_s);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Shell", "Main");
    QDBusConnection::sessionBus().registerObject(u"/Shell"_s, QStringLiteral(PROJECT_ID ".Shell"), &system, QDBusConnection::ExportScriptableSlots);
    QDBusConnection::sessionBus().registerObject(u"/Alarms"_s, &ringing, QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals);
    if (!settings->introDone())
        QTimer::singleShot(1200, &system, [&system] { system.launch(QStringLiteral(PROJECT_ID ".intro")); });
    return app.exec();
}
