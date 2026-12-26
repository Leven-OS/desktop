// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "looks.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUrl>

using namespace Qt::StringLiterals;

QString Looks::folder(const QString &root) { return root + QStringLiteral("/var/lib/" PROJECT_ID "/vzhledy-greeter"); }

bool Looks::validId(const QString &id)
{
    static const QRegularExpression r(u"\\A[a-z0-9][a-z0-9-]{0,39}\\z"_s);
    return r.match(id).hasMatch();
}

QVariantMap Looks::look(const QString &root, const QString &id)
{
    if (id == u"household" || id == u"centered")
        return {{u"id"_s, id}, {u"arrangement"_s, id}};
    const QString s = folder(root) + u'/' + id;
    QFile f(s + u"/design.json"_s);
    if (!validId(id) || !f.open(QIODevice::ReadOnly))
        return {};
    const QJsonObject o = QJsonDocument::fromJson(f.read(64 * 1024)).object();
    const QFileInfo picture(s + u'/' + QFileInfo(o[u"background_mode"_s].toString()).fileName());
    if (o.isEmpty() || !picture.isFile() || !picture.isReadable())
        return {};
    return {{u"id"_s, id}, {u"label"_s, o[u"label"_s].toString(id).left(60)}, {u"arrangement"_s, o[u"arrangement"_s].toString() == u"household" ? u"household"_s : u"centered"_s},
            {u"background_mode"_s, QUrl::fromLocalFile(picture.filePath()).toString()}, {u"darkening"_s, qBound(20, o[u"darkening"_s].toInt(30), 80)}};
}

QVariantList Looks::custom(const QString &root)
{
    QVariantList v;
    for (const QString &id : QDir(folder(root)).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
        if (const auto p = look(root, id); !p.isEmpty())
            v << p;
    return v;
}
