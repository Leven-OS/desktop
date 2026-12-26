// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// Changes the login screen as admin via pkexec: fixed words and paths, image data on stdin
#include "looks.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>
#include <cstdio>
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace {
enum { Done = 0, Unavailable = 1, BadRequest = 2, NotHere = 3 };
QString root;
QString etc() { return root + u"/etc"_s; }

bool write(const QString &file, const QByteArray &data)
{
    QSaveFile f(file);
    if (!QDir().mkpath(QFileInfo(file).path()) || !f.open(QIODevice::WriteOnly) || f.write(data) != data.size())
        return false;
    f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther);
    return f.commit();
}
QString read(const QString &file)
{
    QFile f(file);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.read(1024 * 1024)) : QString();
}
QString settings() { return etc() + QStringLiteral("/" PROJECT_ID "/greeter.json"); }
int selection(const QString &id)
{
    if (Looks::look(root, id).isEmpty())
        return BadRequest;
    return write(settings(), QJsonDocument(QJsonObject{{u"design"_s, id}}).toJson()) ? Done : Unavailable;
}
int description(const QString &id, const QString &label, const QString &arrangement, const QString &darkening)
{
    bool number = false;
    const int z = darkening.toInt(&number);
    if ((arrangement != u"centered" && arrangement != u"household") || !number || z < 20 || z > 80 || label.trimmed().isEmpty() || label.size() > 60)
        return BadRequest;
    const QJsonObject o{{u"label"_s, label.trimmed()}, {u"arrangement"_s, arrangement}, {u"darkening"_s, z}, {u"background_mode"_s, u"background_mode.jpg"_s}};
    return write(Looks::folder(root) + u'/' + id + u"/design.json"_s, QJsonDocument(o).toJson()) ? Done : Unavailable;
}
int add(const QStringList &a)
{
    QFile input;
    constexpr qint64 Most = 20 * 1024 * 1024;
    if (!input.open(stdin, QIODevice::ReadOnly))
        return Unavailable;
    QByteArray data;
    while (data.size() <= Most) {
        const QByteArray d = input.read(1 << 20);
        if (d.isEmpty())
            break;
        data += d;
    }
    if (data.size() > Most || !data.startsWith("\xff\xd8\xff"))
        return BadRequest;
    const QString id = u"v-"_s + QUuid::createUuid().toString(QUuid::Id128).left(12), s = Looks::folder(root) + u'/' + id;
    int v = description(id, a[1], a[2], a[3]);
    if (v == Done)
        v = write(s + u"/background_mode.jpg"_s, data) ? selection(id) : Unavailable;
    if (v != Done)
        QDir(s).removeRecursively();
    return v;
}
int remove(const QString &id)
{
    if (!Looks::validId(id) || !QFileInfo(Looks::folder(root) + u'/' + id).isDir())
        return BadRequest;
    // Switch first, so login never points to something missing
    if (QJsonDocument::fromJson(read(settings()).toUtf8()).object()[u"design"_s].toString() == id)
        if (const int v = selection(u"centered"_s); v != Done)
            return v;
    return QDir(Looks::folder(root) + u'/' + id).removeRecursively() ? Done : Unavailable;
}
// Our screen greets after the next boot, the running one is left alone
int turn_on()
{
    const QString service = u"/usr/lib/systemd/system/greetd.service"_s;
    if (!QFileInfo::exists(root + service))
        return NotHere;
    QString who = root.isEmpty() ? QString() : u"_greetd"_s;
    for (const char *u : {"_greetd", "greeter"})
        if (who.isEmpty() && getpwnam(u))
            who = QString::fromLatin1(u);
    if (who.isEmpty())
        return NotHere;
    const QString file = etc() + u"/greetd/config.toml"_s, old = read(file);
    const QString partition = u"[default_session]\ncommand = \"" GREETER_SESSION "\"\nuser = \"%1\"\n"_s.arg(who);
    static const QRegularExpression je(u"^\\s*\\[default_session\\]\\s*$.*?(?=^\\s*\\[|\\z)"_s, QRegularExpression::MultilineOption | QRegularExpression::DotMatchesEverythingOption);
    QString fresh = old;
    if (old.trimmed().isEmpty())
        fresh = u"[terminal]\nvt = 7\n\n"_s + partition;
    else if (const auto m = je.match(old); m.hasMatch())
        fresh.replace(m.capturedStart(), m.capturedLength(), partition + u'\n');
    else
        fresh += u'\n' + partition;
    if (!old.isEmpty() && !QFile::exists(file + u".original"_s) && !write(file + u".original"_s, old.toUtf8()))
        return Unavailable;
    if (!write(file, fresh.toUtf8()))
        return Unavailable;
    // Debian and Ubuntu also name the display manager here, others refuse to start otherwise
    const QString debian = etc() + u"/X11/default-display-manager"_s;
    if (QFile::exists(debian) && !write(debian, "/usr/sbin/greetd\n"))
        return Unavailable;
    const QByteArray link = QFile::encodeName(etc() + u"/systemd/system/display-manager.service"_s), beside = link + ".newer";
    QDir().mkpath(etc() + u"/systemd/system"_s);
    unlink(beside.constData());
    return symlink(service.toUtf8().constData(), beside.constData()) == 0 && rename(beside.constData(), link.constData()) == 0 ? Done : Unavailable;
}
}

int main(int argc, char **argv)
{
    QStringList a;
    for (int i = 1; i < argc; ++i)
        a << QString::fromUtf8(argv[i]);
    // Another folder for tests only, never used as root
    root = geteuid() == 0 ? QString() : qEnvironmentVariable("LEVEN_ROOT");
    umask(022);
    const QString co = a.value(0);
    if (co == u"selection" && a.size() == 2)
        return selection(a[1]);
    if (co == u"add" && a.size() == 4)
        return add(a);
    if (co == u"modify" && a.size() == 5)
        return Looks::look(root, a[1])[u"background_mode"_s].isNull() ? int(BadRequest) : description(a[1], a[2], a[3], a[4]);
    if (co == u"remove" && a.size() == 2)
        return remove(a[1]);
    if (co == u"turn_on" && a.size() == 1)
        return turn_on();
    fputs("leven-greeter-apply selection ID | add NAME centered|household DIMMING <image.jpg | modify ID NAME LAYOUT DIMMING | remove ID | turn_on\n", stderr);
    return BadRequest;
}
