// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// Stand-in verifier for tests only; password is "spravne". Args: [number of admins] [pin]
#include "../src/window.h"
#include "../src/request.h"
#include "design.h"
#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QTimer>

using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    QQuickWindow::setDefaultAlphaBuffer(true);
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral(PROJECT_ID ".authprompt"));
    app.setDesktopFileName(QStringLiteral(PROJECT_ID ".authprompt"));
    Design::prepare(app, "authprompt");
    const auto writeOut = [](const QString &t) { printf("%s\n", qPrintable(t)); fflush(stdout); };
    Request z;
    QVariantList people{QVariantMap{{u"id"_s, u"jana"_s}, {u"name"_s, u"Jana Nováková"_s}, {u"ja"_s, true}}, QVariantMap{{u"id"_s, u"petr"_s}, {u"name"_s, u"Petr Novák"_s}, {u"ja"_s, false}}};
    people.resize(std::clamp(app.arguments().value(1, u"1"_s).toInt(), 1, 2));
    z.apply(u"Pro změnu data a času je potřeba ověření."_s, u"Nastavení"_s, u"preferences-system"_s, people,
             {QVariantList{u"Akce"_s, u"org.freedesktop.timedate1.set-time"_s}, QVariantList{u"Program"_s, u"/usr/bin/leven-settings"_s}});
    QObject::connect(&z, &Request::entered, &app, [&](const QString &who, const QString &secret) {
        // The empty answer asks for the password instead of the PIN
        if (secret.isEmpty()) {
            writeOut(u"skipped"_s);
            z.asked(false);
            return;
        }
        writeOut(u"entered "_s + who);
        QTimer::singleShot(1200, &z, [&z, success = secret == u"spravne"_s || secret == u"123456"_s] { z.result(success); });
    });
    QObject::connect(&z, &Request::done, &app, [&] { writeOut(u"allowed"_s); app.quit(); });
    QObject::connect(&z, &Request::cancelled, &app, [&] { writeOut(u"cancelled"_s); app.quit(); });
    if (app.arguments().value(2) == u"pin"_s)
        z.asked(true);
    QQmlEngine machine;
    machine.addImportPath(u"qrc:/"_s);
    const std::unique_ptr<QQuickWindow> window(revealRequest(machine, z));
    return window ? app.exec() : 1;
}
