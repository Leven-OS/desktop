// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "apps/after-startup.h"
#include "account/hello.h"
#include "account/welcome.h"
#include "programs.h"
#include "apps/defaults.h"
#include "language/time.h"
#include "language/language.h"
#include "language/keyboard.h"
#include "settings.h"
#include "screens.h"
#include "network/internet.h"
#include "network/protection.h"
#include "network/profile.h"
#include "network/proxy.h"
#include "network/vpn.h"
#include "sharing.h"
#include "backlight.h"
#include "compressed-memory.h"
#include "connection.h"
#include "account/accounts.h"
#include "account/fingerprint.h"
#include "devices/system-extras.h"
#include "language/shortcuts.h"
#include "account/online.h"
#include "devices/bluetooth.h"
#include "devices/computer.h"
#include "devices/message.h"
#include "intro/cinnamon.h"
#include <QDBusConnection>
#include "devices/mice.h"
#include "devices/power.h"
#include "devices/printers.h"
#include "devices/cleanup.h"
#include "devices/accessibility.h"
#include "devices/window-behavior.h"
#include "apps/notifiers.h"
#include "apps/updates.h"
#include "apps/system.h"
#include "apps/privacy.h"
#include "apps/permissions.h"
#include "apps/backup.h"
#include "design.h"
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickWindow>
#include <memory>

using namespace Qt::StringLiterals;

// Created on first use by a page, so app start does not wait for services
template<typename T> static void expose(const char *name)
{
    qmlRegisterSingletonType<T>("SettingsApp.Core", 1, 0, name, [](QQmlEngine *, QJSEngine *) { return new T; });
}

int main(int argc, char **argv)
{
    QQuickWindow::setDefaultAlphaBuffer(true);
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral(PROJECT_ID ".settings"));
    app.setApplicationVersion(QStringLiteral(VERSION));
    app.setDesktopFileName(QStringLiteral(PROJECT_ID ".settings"));

    // Menu query of what can be found in Settings, without window or services
    if (app.arguments().contains(u"--textLookup"_s)) {
        Design::prepare(app, "settings");
        QQmlEngine machine;
        machine.addImportPath(u"qrc:/"_s);
        QQmlComponent c(&machine, u"SettingsApp"_s, u"TextLookup"_s);
        const std::unique_ptr<QObject> o(c.create());
        QVariant v;
        if (!o || !QMetaObject::invokeMethod(o.get(), "listing", Q_RETURN_ARG(QVariant, v)))
            return qWarning() << c.errors(), 1;
        fputs(v.toString().toUtf8().constData(), stdout);
        return 0;
    }

    const bool intro = app.arguments().contains(u"--intro"_s);
    if (intro) {
        app.setApplicationName(QStringLiteral(PROJECT_ID ".intro"));
        app.setDesktopFileName(QStringLiteral(PROJECT_ID ".intro"));
        if (!QDBusConnection::sessionBus().registerService(QStringLiteral(PROJECT_ID ".Intro")))
            return 0;
    }
    Connection connection;
    if (!intro && !connection.signIn(app.arguments().value(1)))
        return 0;

    Design::prepare(app, "settings");
    Design::loadAllFonts();
    qmlRegisterSingletonInstance("SettingsApp.Core", 1, 0, "Connection", &connection);

    auto *wayland = app.nativeInterface<QNativeInterface::QWaylandApplication>();
    Screens screens(wayland ? wayland->display() : nullptr);
    qmlRegisterSingletonInstance("SettingsApp.Core", 1, 0, "Screens", &screens);
    expose<Internet>("Internet");
    expose<Profile>("Profile");
    expose<Vpn>("Vpn");
    expose<Proxy>("Proxy");
    expose<Protection>("Protection");
    expose<Accounts>("Accounts");
    expose<Fingerprint>("Fingerprint");
    expose<SystemExtras>("SystemExtras");
    expose<Shortcuts>("Shortcuts");
    expose<Hello>("Hello");
    expose<Online>("Online");
    expose<Welcome>("Welcome");
    expose<Language>("Language");
    expose<Keyboard>("Keyboard");
    expose<Cas>("Cas");
    expose<Bluetooth>("Bluetooth");
    expose<Sharing>("Sharing");
    expose<Backlight>("Backlight");
    expose<CompressedMemory>("CompressedMemory");
    expose<Defaults>("Defaults");
    expose<Programs>("Programs");
    expose<AfterStartup>("AfterStartup");
    expose<Computer>("Computer");
    expose<Message>("Message");
    expose<Mice>("Mice");
    expose<Power>("Power");
    expose<Accessibility>("Accessibility");
    expose<WindowBehavior>("WindowBehavior");
    expose<Printers>("Printers");
    expose<Cleanup>("Cleanup");
    expose<Notifiers>("Notifiers");
    expose<Privacy>("Privacy");
    expose<Access>("Access");
    expose<Updates>("Updates");
    expose<SystemUpdate>("SystemUpdate");
    expose<Backups>("Backups");
    expose<Cinnamon>("Cinnamon");

    QQmlApplicationEngine engine;
    engine.addImportPath(u"qrc:/"_s);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("SettingsApp", intro ? "Intro" : "Main");
    if (!engine.rootObjects().isEmpty())
        connection.setWindow(qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()));
    return app.exec();
}
