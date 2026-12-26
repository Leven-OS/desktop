// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "file-picker.h"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QUrl>

using namespace Qt::StringLiterals;

// a(sa(us)): name and patterns, 0 = *.png, 1 = image/png
struct PortalPattern { uint kind = 0; QString pattern; };
struct PortalFilter { QString label; QList<PortalPattern> patterns; };
// a(ssa(ss)s): custom program option, only its default is known
struct PortalChoice { QString id, label; };
struct PortalOption { QString id, label; QList<PortalChoice> choices; QString defaults; };
Q_DECLARE_METATYPE(PortalPattern)
Q_DECLARE_METATYPE(PortalFilter)
Q_DECLARE_METATYPE(PortalChoice)
Q_DECLARE_METATYPE(PortalOption)
static QDBusArgument &operator<<(QDBusArgument &a, const PortalPattern &v) { a.beginStructure(); a << v.kind << v.pattern; a.endStructure(); return a; }
static const QDBusArgument &operator>>(const QDBusArgument &a, PortalPattern &v) { a.beginStructure(); a >> v.kind >> v.pattern; a.endStructure(); return a; }
static QDBusArgument &operator<<(QDBusArgument &a, const PortalFilter &v) { a.beginStructure(); a << v.label << v.patterns; a.endStructure(); return a; }
static const QDBusArgument &operator>>(const QDBusArgument &a, PortalFilter &v) { a.beginStructure(); a >> v.label >> v.patterns; a.endStructure(); return a; }
static QDBusArgument &operator<<(QDBusArgument &a, const PortalChoice &v) { a.beginStructure(); a << v.id << v.label; a.endStructure(); return a; }
static const QDBusArgument &operator>>(const QDBusArgument &a, PortalChoice &v) { a.beginStructure(); a >> v.id >> v.label; a.endStructure(); return a; }
static QDBusArgument &operator<<(QDBusArgument &a, const PortalOption &v) { a.beginStructure(); a << v.id << v.label << v.choices << v.defaults; a.endStructure(); return a; }
static const QDBusArgument &operator>>(const QDBusArgument &a, PortalOption &v) { a.beginStructure(); a >> v.id >> v.label >> v.choices >> v.defaults; a.endStructure(); return a; }

FilePicker::FilePicker(QObject *portal) : QDBusAbstractAdaptor(portal)
{
    qDBusRegisterMetaType<PortalPattern>();
    qDBusRegisterMetaType<QList<PortalPattern>>();
    qDBusRegisterMetaType<PortalFilter>();
    qDBusRegisterMetaType<QList<PortalFilter>>();
    qDBusRegisterMetaType<PortalChoice>();
    qDBusRegisterMetaType<QList<PortalChoice>>();
    qDBusRegisterMetaType<PortalOption>();
    qDBusRegisterMetaType<QList<PortalOption>>();
}

// Paths arrive as null-terminated bytes
static QString path(const QVariant &v)
{
    QByteArray b = v.toByteArray();
    if (const auto i = b.indexOf('\0'); i >= 0)
        b.truncate(i);
    return QFile::decodeName(b);
}

uint FilePicker::OpenFile(const QDBusObjectPath &request, const QString &, const QString &owner, const QString &headline, const QVariantMap &options, const QDBusMessage &message, QVariantMap &)
{
    reveal(options.value(u"directory"_s).toBool() ? u"folder"_s : u"openButton"_s, request, owner, headline, options, message);
    return 0;
}
uint FilePicker::SaveFile(const QDBusObjectPath &request, const QString &, const QString &owner, const QString &headline, const QVariantMap &options, const QDBusMessage &message, QVariantMap &)
{
    reveal(u"saveOption"_s, request, owner, headline, options, message);
    return 0;
}
uint FilePicker::SaveFiles(const QDBusObjectPath &request, const QString &, const QString &owner, const QString &headline, const QVariantMap &options, const QDBusMessage &message, QVariantMap &)
{
    reveal(u"saveMultiple"_s, request, owner, headline, options, message);
    return 0;
}

void FilePicker::reveal(const QString &kind, const QDBusObjectPath &request, const QString &owner, const QString &headline, const QVariantMap &options, const QDBusMessage &message)
{
    message.setDelayedReply(true);
    const auto filters = qdbus_cast<QList<PortalFilter>>(options.value(u"filters"_s));
    auto menu = filters;
    int chosenOne = 0;
    if (options.contains(u"current_filter"_s)) {
        const auto f = qdbus_cast<PortalFilter>(options.value(u"current_filter"_s));
        chosenOne = int(std::find_if(menu.cbegin(), menu.cend(), [&](const PortalFilter &x) { return x.label == f.label; }) - menu.cbegin());
        if (chosenOne == menu.size() && !f.label.isEmpty())
            menu << f;
    }
    QJsonArray list, names;
    for (const auto &f : std::as_const(menu)) {
        QJsonArray patterns, mime;
        for (const auto &v : f.patterns)
            (v.kind == 0 ? patterns : mime) << v.pattern;
        list << QJsonObject{{u"label"_s, f.label}, {u"patterns"_s, patterns}, {u"mime"_s, mime}};
    }
    for (const auto &b : qdbus_cast<QList<QByteArray>>(options.value(u"files"_s)))
        names << path(b);
    // GTK button label has a mnemonic underscore
    QString button = options.value(u"accept_label"_s).toString();
    button.remove(u'_');
    const QString file = path(options.value(u"current_file"_s));
    QString folder = path(options.value(u"current_folder"_s)), name = options.value(u"current_name"_s).toString();
    if (!file.isEmpty()) {
        folder = QFileInfo(file).path();
        name = QFileInfo(file).fileName();
    }
    if (!QFileInfo(folder).isDir())
        folder = QDir::homePath();
    const QJsonObject assignment{{u"kind"_s, kind}, {u"headline"_s, headline}, {u"button"_s, button}, {u"more"_s, options.value(u"multiple"_s).toBool()}, {u"filters"_s, list},
        {u"filterMode"_s, chosenOne}, {u"name"_s, name}, {u"names"_s, names}, {u"owner"_s, owner.startsWith(u"wayland:") ? owner.mid(8) : QString()}};

    auto *window = new QProcess(this);
    auto *demand = new PortalRequest(window);
    auto bus = QDBusConnection::sessionBus();
    bus.registerObject(request.path(), demand, QDBusConnection::ExportScriptableSlots);
    connect(demand, &PortalRequest::closeAction, window, &QProcess::terminate);
    const auto programOptions = qdbus_cast<QList<PortalOption>>(options.value(u"choices"_s));
    // 0 = selected, 1 = cancelled by user, 2 = window failed to show
    const auto end = [=](uint how) {
        if (window->property("replied").toBool())
            return;
        window->setProperty("replied", true);
        QVariantMap v;
        const auto o = QJsonDocument::fromJson(window->readAllStandardOutput().trimmed()).object();
        const auto addresses = o[u"addresses"_s].toArray();
        if (how == 0 && addresses.isEmpty())
            how = 1;
        if (how == 0) {
            QStringList uris;
            for (const auto &a : addresses)
                uris << a.toString();
            v[u"uris"_s] = uris;
            v[u"writable"_s] = true;
            if (const int f = o[u"filterMode"_s].toInt(); f >= 0 && f < menu.size())
                v[u"current_filter"_s] = QVariant::fromValue(menu[f]);
            QList<PortalChoice> chosen;
            for (const auto &x : programOptions)
                chosen << PortalChoice{x.id, x.defaults.isEmpty() ? (x.choices.isEmpty() ? u"false"_s : x.choices.first().id) : x.defaults};
            v[u"choices"_s] = QVariant::fromValue(chosen);
        }
        QDBusConnection::sessionBus().send(message.createReply(QVariantList{how, v}));
        QDBusConnection::sessionBus().unregisterObject(request.path());
        window->deleteLater();
    };
    connect(window, &QProcess::finished, this, [=](int, QProcess::ExitStatus s) { end(s == QProcess::NormalExit ? 0 : 1); });
    connect(window, &QProcess::errorOccurred, this, [=](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) end(2); });
    window->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    window->start(u"leven-files"_s, {u"--selection"_s, folder});
    window->write(QJsonDocument(assignment).toJson(QJsonDocument::Compact) + '\n');
}
