// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "stash.h"
#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMimeData>
#include <QMimeDatabase>
#include <QSaveFile>

using namespace Qt::StringLiterals;

Stash::Stash(const QString &file, QObject *parent) : QAbstractListModel(parent), m_file(file)
{
    load();
    restore();
}

QHash<int, QByteArray> Stash::roleNames() const
{
    return {{Label, "label"}, {Description, "description"}, {Address, "address"}, {Text, "text"}, {Picture, "picture"}, {Marker, "marker"}, {Pinned, "pinned"}, {Exists, "exists"}};
}

QVariant Stash::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const Vec &v = m_things[index.row()];
    const bool file = !v.address.isEmpty();
    const QFileInfo f(v.address.toLocalFile());
    switch (role) {
    case Label: return file ? (v.address.isLocalFile() ? f.fileName() : v.address.toDisplayString()) : v.text.simplified().left(200);
    case Description:
        if (!file)
            return tr("Text, %n character(s)", nullptr, int(v.text.size()));
        if (!v.address.isLocalFile())
            return tr("Link");
        if (!f.exists())
            return tr("The file is no longer in its place");
        if (!f.isDir() && f.size() < 1000)
            return u"%1 B"_s.arg(f.size());
        return f.isDir() ? tr("Folder") : QLocale().formattedDataSize(f.size(), 1, QLocale::DataSizeTraditionalFormat);
    case Address: return v.address;
    case Text: return v.text;
    case Marker: return file ? QMimeDatabase().mimeTypeForUrl(v.address).iconName() : u"text-x-generic"_s;
    case Picture: return file && v.address.isLocalFile() && f.exists() && QMimeDatabase().mimeTypeForFile(f, QMimeDatabase::MatchExtension).name().startsWith("image/"_L1) ? v.address : QUrl();
    case Pinned: return v.pinned;
    case Exists: return !v.address.isLocalFile() || f.exists();
    }
    return {};
}

void Stash::insert(const Vec &vec)
{
    for (int i = 0; i < m_things.size(); ++i)
        if (m_things[i].address == vec.address && m_things[i].text == vec.text) {
            m_things[i].time = vec.time;
            if (i > 0) {
                beginMoveRows({}, i, i, {}, 0);
                m_things.move(i, 0);
                endMoveRows();
            }
            return;
        }
    beginInsertRows({}, 0, 0);
    m_things.prepend(vec);
    endInsertRows();
    for (int i = int(m_things.size()) - 1; m_things.size() > Most && i > 0; --i)
        if (!m_things[i].pinned) {
            beginRemoveRows({}, i, i);
            m_things.removeAt(i);
            endRemoveRows();
        }
}

int Stash::addFiles(const QList<QUrl> &addresses)
{
    const int pred = count();
    for (const QUrl &a : addresses)
        if (a.isValid() && !a.isEmpty())
            insert({a, {}, QDateTime::currentDateTimeUtc()});
    save();
    Q_EMIT countEdited();
    return count() - pred;
}

bool Stash::addText(const QString &text)
{
    // Over a million characters is not a note
    if (text.trimmed().isEmpty() || text.size() > 1'000'000)
        return false;
    insert({{}, text, QDateTime::currentDateTimeUtc()});
    save();
    Q_EMIT countEdited();
    return true;
}

bool Stash::keepText(const QString &text)
{
    if (!addText(text))
        return false;
    if (!m_things.first().pinned)
        pin(0);
    return true;
}

void Stash::remove(int line)
{
    if (line < 0 || line >= m_things.size())
        return;
    beginRemoveRows({}, line, line);
    m_things.removeAt(line);
    endRemoveRows();
    save();
    Q_EMIT countEdited();
}

void Stash::pin(int line)
{
    if (line < 0 || line >= m_things.size())
        return;
    m_things[line].pinned = !m_things[line].pinned;
    m_things[line].time = QDateTime::currentDateTimeUtc();
    Q_EMIT dataChanged(index(line), index(line));
    save();
}

void Stash::emptyOut()
{
    beginResetModel();
    m_things.removeIf([](const Vec &v) { return !v.pinned; });
    endResetModel();
    save();
    Q_EMIT countEdited();
}

void Stash::copy(int line) const
{
    if (line < 0 || line >= m_things.size())
        return;
    auto *d = new QMimeData;
    const Vec &v = m_things[line];
    if (v.address.isEmpty()) {
        d->setText(v.text);
    } else {
        d->setUrls({v.address});
        d->setData(u"x-special/gnome-copied-files"_s, "copy\n" + v.address.toEncoded());
    }
    QGuiApplication::clipboard()->setMimeData(d);
}

void Stash::restore()
{
    const QDateTime clamp = QDateTime::currentDateTimeUtc().addDays(-DaysLeft);
    const auto hasExpired = [&](const Vec &v) { return !v.pinned && v.time < clamp; };
    if (std::any_of(m_things.cbegin(), m_things.cend(), hasExpired)) {
        beginResetModel();
        m_things.removeIf(hasExpired);
        endResetModel();
        save();
        Q_EMIT countEdited();
    } else if (!m_things.isEmpty()) {
        Q_EMIT dataChanged(index(0), index(int(m_things.size()) - 1));
    }
}

void Stash::load()
{
    QFile f(m_file);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const auto doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject()) {
        // Keep a corrupted file aside, do not overwrite
        QFile::rename(m_file, m_file + u".poskozeno-"_s + QDateTime::currentDateTimeUtc().toString(u"yyyyMMddhhmmss"_s));
        qWarning("Shelf was damaged, starting empty");
        return;
    }
    for (const auto &j : doc.object().value(u"things"_s).toArray()) {
        const auto o = j.toObject();
        const Vec v{QUrl(o.value(u"address"_s).toString()), o.value(u"text"_s).toString(), QDateTime::fromString(o.value(u"time"_s).toString(), Qt::ISODate), o.value(u"pinned"_s).toBool()};
        if ((!v.address.isEmpty() || !v.text.isEmpty()) && v.time.isValid())
            m_things << v;
    }
}

void Stash::save() const
{
    QJsonArray pole;
    for (const Vec &v : m_things) {
        QJsonObject o{{u"time"_s, v.time.toString(Qt::ISODate)}, {u"pinned"_s, v.pinned}};
        v.address.isEmpty() ? o.insert(u"text"_s, v.text) : o.insert(u"address"_s, v.address.toString(QUrl::FullyEncoded));
        pole << o;
    }
    QDir().mkpath(QFileInfo(m_file).path());
    QSaveFile f(m_file);
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(QJsonObject{{u"version"_s, 1}, {u"things"_s, pole}}).toJson()) < 0)
        return qWarning("Cannot save the shelf: %s", qUtf8Printable(f.errorString()));
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    if (!f.commit())
        qWarning("Cannot save the shelf: %s", qUtf8Printable(f.errorString()));
}
