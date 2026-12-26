// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "people.h"
#include <QCollator>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <fcntl.h>
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace {
// UID range of human accounts
std::pair<uint, uint> bounds()
{
    uint od = 1000, po = 60000;
    QFile f(u"/etc/login.defs"_s);
    if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QString text = QString::fromUtf8(f.readAll());
        static const QRegularExpression clamp(u"^\\s*UID_(MIN|MAX)\\s+(\\d+)"_s, QRegularExpression::MultilineOption);
        for (const auto &m : clamp.globalMatch(text))
            (m.captured(1) == u"MIN" ? od : po) = m.captured(2).toUInt();
    }
    return {od, po};
}

// Shared folder: only a regular file owned by that user counts
QByteArray theirFile(const QString &file, uint uid, qint64 most)
{
    const int fd = open(QFile::encodeName(file).constData(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return {};
    struct stat s;
    QFile f;
    if (fstat(fd, &s) != 0 || !S_ISREG(s.st_mode) || s.st_uid != uid || s.st_size > most || !f.open(fd, QIODevice::ReadOnly, QFile::AutoCloseHandle)) {
        if (!f.isOpen())
            close(fd);
        return {};
    }
    return f.read(most);
}
}

People::People(QObject *parent)
    : QObject(parent)
{
    const auto [od, po] = bounds();
    // Tests supply their own account file, else the system's
    const QByteArray test = qgetenv("LEVEN_ACCOUNTS");
    FILE *f = test.isEmpty() ? nullptr : fopen(test.constData(), "re");
    if (test.isEmpty())
        setpwent();
    while (const passwd *p = f ? fgetpwent(f) : test.isEmpty() ? getpwent() : nullptr) {
        const QString shell = QString::fromLocal8Bit(p->pw_shell);
        if (p->pw_uid < od || p->pw_uid > po || shell.endsWith(u"/nologin") || shell.endsWith(u"/false"))
            continue;
        const QString id = QString::fromLocal8Bit(p->pw_name);
        const QString whole = QString::fromLocal8Bit(p->pw_gecos).section(u',', 0, 0).trimmed();
        const QString picture = qEnvironmentVariable("LEVEN_PICTURES", u"/var/lib/AccountsService/icons"_s) + u'/' + id;
        m_list << QVariantMap{{u"id"_s, id}, {u"uid"_s, p->pw_uid}, {u"name"_s, whole.isEmpty() ? id : whole}, {u"picture"_s, QFileInfo(picture).isReadable() ? QUrl::fromLocalFile(picture).toString() : QString()}};
    }
    f ? void(fclose(f)) : endpwent();
    const QString latest = QSettings(u"greeter"_s).value(u"latest"_s).toString();
    QCollator abeceda;
    std::sort(m_list.begin(), m_list.end(), [&](const QVariant &a, const QVariant &b) {
        const auto x = a.toMap(), y = b.toMap();
        const bool xp = x[u"id"_s] == latest, yp = y[u"id"_s] == latest;
        return xp != yp ? xp : abeceda.compare(x[u"name"_s].toString(), y[u"name"_s].toString()) < 0;
    });
}

void People::remember(const QString &id) const
{
    QSettings(u"greeter"_s).setValue(u"latest"_s, id);
}

void People::showDesign(const QString &id)
{
    QVariantMap v;
    for (const auto &c : std::as_const(m_list)) {
        const auto m = c.toMap();
        if (m[u"id"_s] != id)
            continue;
        const uint uid = m[u"uid"_s].toUInt();
        const QString s = qEnvironmentVariable("LEVEN_ROOT") + QStringLiteral("/var/lib/" PROJECT_ID "/people/") + QString::number(uid);
        v = QJsonDocument::fromJson(theirFile(s + u".json"_s, uid, 64 * 1024)).object().toVariantMap();
        v.remove(u"background_mode"_s);
        const QByteArray picture = v[u"picture"_s].toString().isEmpty() ? QByteArray() : theirFile(s + u".jpg"_s, uid, 20 * 1024 * 1024);
        if (picture.startsWith("\xff\xd8\xff")) {
            // Own copy: the original could be swapped between check and display
            const QString folder = QStandardPaths::writableLocation(QStandardPaths::CacheLocation), mine = folder + u'/' + QString::number(uid) + u".jpg"_s;
            QFile f(mine);
            bool ok = f.open(QIODevice::ReadOnly) && f.readAll() == picture;
            if (!ok) {
                QSaveFile g(mine);
                ok = QDir().mkpath(folder) && g.open(QIODevice::WriteOnly) && g.write(picture) == picture.size() && g.commit();
            }
            if (ok)
                v[u"background_mode"_s] = QUrl::fromLocalFile(mine).toString();
        }
    }
    if (v == m_design)
        return;
    m_design = v;
    Q_EMIT designChanged();
}
