// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// Password window started by agent.cpp: JSON lines on stdin and stdout
#include "window.h"
#include "design.h"
#include "request.h"
#include <KApplicationTrader>
#include <KService>
#include <KUser>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSocketNotifier>
#include <cstdio>
#include <iostream>
#include <string>
#include <unistd.h>

using namespace Qt::StringLiterals;

static void textLabel(const QJsonObject &o)
{
    const QByteArray b = QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n';
    fwrite(b.constData(), 1, size_t(b.size()), stdout);
    fflush(stdout);
}
static QJsonObject cti(bool &end)
{
    std::string r;
    end = !std::getline(std::cin, r);
    return QJsonDocument::fromJson(QByteArray::fromStdString(r)).object();
}

int main(int argc, char **argv)
{
    bool end = false;
    const QJsonObject z = cti(end);
    if (end || z.isEmpty())
        return 2;
    QQuickWindow::setDefaultAlphaBuffer(true);
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral(PROJECT_ID ".authprompt"));
    app.setDesktopFileName(QStringLiteral(PROJECT_ID ".authprompt"));
    Design::prepare(app, "authprompt");

    QVariantList people;
    int order = 0, ja = 0;
    for (const auto &j : z[u"people"_s].toArray()) {
        const KUser c(j.toString());
        const bool sam = c.userId() == KUserId::currentUserId();
        if (sam)
            ja = order;
        const QString whole = c.property(KUser::FullName).toString();
        people << QVariantMap{{u"id"_s, order++}, {u"name"_s, whole.isEmpty() ? j.toString() : whole}, {u"picture"_s, c.faceIconPath()}, {u"ja"_s, sam}};
    }
    if (people.isEmpty())
        return 2;
    QString program, icon;
    const QString path = QFileInfo(u"/proc/%1/exe"_s.arg(z[u"pid"_s].toString().toInt())).symLinkTarget();
    if (const QString name = QFileInfo(path).fileName(); !name.isEmpty()) {
        const auto found = KApplicationTrader::query([&](const KService::Ptr &s) { return QFileInfo(s->exec().section(u' ', 0, 0)).fileName() == name && !s->noDisplay(); });
        if (!found.isEmpty()) {
            program = found.first()->name();
            icon = found.first()->icon();
        }
    }
    QVariantList specifics{QVariant(QVariantList{QCoreApplication::translate("Request", "Action"), z[u"action"_s].toString()})};
    if (!path.isEmpty())
        specifics << QVariant(QVariantList{QCoreApplication::translate("Request", "Program"), path});
    if (const QString p = z[u"command"_s].toString(); !p.isEmpty())
        specifics << QVariant(QVariantList{QCoreApplication::translate("Request", "Command"), p});

    Request request;
    request.apply(z[u"message"_s].toString(), program, icon, people, specifics);
    request.selection(ja);
    QObject::connect(&request, &Request::entered, &app, [](const QString &who, const QString &secret) { textLabel({{u"who"_s, who.toInt()}, {u"secret"_s, secret}}); });
    QObject::connect(&request, &Request::chosenChanged, &app, [&] { textLabel({{u"who"_s, request.chosenOne()}}); });
    QObject::connect(&request, &Request::cancelled, &app, [&] { app.exit(1); });
    if (ja)
        textLabel({{u"who"_s, ja}});
    QQmlEngine machine;
    machine.addImportPath(u"qrc:/"_s);
    auto *window = revealRequest(machine, request);
    if (!window)
        return 2;
    QSocketNotifier input(STDIN_FILENO, QSocketNotifier::Read);
    QObject::connect(&input, &QSocketNotifier::activated, &app, [&] {
        do {
            bool nothing = false;
            const QJsonObject o = cti(nothing);
            if (nothing) {
                app.exit(1);
                return;
            }
            if (o.contains(u"pin"_s))
                request.asked(o[u"pin"_s].toBool());
            else if (o[u"yes"_s].toBool())
                app.exit(0);
            else
                request.result(false);
        } while (std::cin.rdbuf()->in_avail() > 0);
    });
    const int v = app.exec();
    delete window;
    return v;
}
