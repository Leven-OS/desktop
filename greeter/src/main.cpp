// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "greetd.h"
#include "people.h"
#include "computer.h"
#include "desktop.h"
#include "property-value.h"
#include "design.h"
#include <QFile>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QScreen>
#include <QTimer>

using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral(PROJECT_ID ".greeter"));
    app.setOrganizationName(QStringLiteral(PROJECT_ID));
    app.setDesktopFileName(QStringLiteral(PROJECT_ID ".greeter"));
    app.setQuitOnLastWindowClosed(false);
    Design::prepare(app, "greeter");
    auto *greetd = new Greetd(&app);
    qmlRegisterSingletonInstance("Greeter.Core", 1, 0, "Greetd", greetd);
    qmlRegisterSingletonInstance("Greeter.Core", 1, 0, "People", new People(&app));
    qmlRegisterSingletonInstance("Greeter.Core", 1, 0, "Environment", new Environment(&app));
    qmlRegisterType<Computer>("Greeter.Core", 1, 0, "Computer");
    qmlRegisterType<PropertyValue>("Greeter.Core", 1, 0, "PropertyValue");
    // The desktop starts only after this program exits
    QObject::connect(greetd, &Greetd::launched, &app, [] {
        // leven-greeter-session tells success from a crash by this
        if (QFile f(qEnvironmentVariable("LEVEN_DONE")); !f.fileName().isEmpty())
            (void)f.open(QIODevice::WriteOnly);
    });
    QObject::connect(greetd, &Greetd::launched, &app, &QGuiApplication::quit, Qt::QueuedConnection);

    QQmlEngine machine;
    machine.addImportPath(u"qrc:/"_s);
    QHash<QScreen *, QQuickView *> windows;
    const auto align = [&] {
        for (auto *s : app.screens()) {
            auto *&window = windows[s];
            if (!window) {
                window = new QQuickView(&machine, nullptr);
                window->setResizeMode(QQuickView::SizeRootObjectToView);
                window->setColor(Qt::black);
                window->setScreen(s);
                window->setGeometry(s->geometry());
                window->setInitialProperties({{u"main"_s, s == app.primaryScreen()}});
                window->loadFromModule("Greeter", "ScreenView");
                window->showFullScreen();
            } else if (window->rootObject()) {
                window->rootObject()->setProperty("main", s == app.primaryScreen());
            }
        }
    };
    QObject::connect(&app, &QGuiApplication::screenAdded, &app, align);
    QObject::connect(&app, &QGuiApplication::primaryScreenChanged, &app, align);
    QObject::connect(&app, &QGuiApplication::screenRemoved, &app, [&](QScreen *s) { delete windows.take(s); });
    align();
    // Marks the new system version as working after 10 s of real drawing (updates/leven-version)
    if (auto *window = windows.value(app.primaryScreen()))
        QObject::connect(window, &QQuickWindow::frameSwapped, &app, [&app] {
            QTimer::singleShot(10000, &app, [] {
                if (QFile f(qEnvironmentVariable("XDG_RUNTIME_DIR") + u"/leven-greeter-revealed"_s); f.open(QIODevice::WriteOnly))
                    f.write("1");
            });
        }, Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
    const int result = app.exec();
    qDeleteAll(windows);
    return result;
}
