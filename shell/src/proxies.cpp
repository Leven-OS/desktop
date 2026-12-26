// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "proxies.h"
#include <KDesktopFile>
#include <KIO/CopyJob>
#include "opening.h"
#include <KConfigGroup>
#include <QClipboard>
#include <QCollator>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QMimeDatabase>
#include <QSaveFile>
#include <QSet>

using namespace Qt::StringLiterals;

Proxies::Proxies(const QString &folder, const QString &memory, QObject *parent) : QAbstractListModel(parent), m_folder(folder), m_memory(memory)
{
    QFile f(m_memory);
    if (f.open(QIODevice::ReadOnly)) {
        const auto everything = QJsonDocument::fromJson(f.readAll()).object();
        const auto o = everything.value(u"icons"_s).toObject();
        static const QStringList kinds{u"clock"_s, u"calendar"_s, u"note"_s};
        for (const auto &w : everything.value(u"widgets"_s).toArray())
            if (kinds.contains(w[u"kind"_s].toString()))
                m_widgets << QVariantMap{{u"kind"_s, w[u"kind"_s].toString()}, {u"r"_s, w[u"r"_s].toInt()}, {u"y"_s, w[u"y"_s].toInt()}, {u"text"_s, w[u"text"_s].toString()}};
        for (auto i = o.begin(); i != o.end(); ++i)
            m_spots.insert(i.key(), {i->toArray().at(0).toInt(), i->toArray().at(1).toInt()});
    }
    m_again.setSingleShot(true);
    m_again.setInterval(120);
    connect(&m_again, &QTimer::timeout, this, &Proxies::load);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_again, qOverload<>(&QTimer::start));
    QDir().mkpath(m_folder);
    load();
}

QHash<int, QByteArray> Proxies::roleNames() const
{
    return {{FileEntry, "file"}, {Label, "label"}, {Icon, "icon"}, {Address, "address"}, {Picture, "picture"}, {Column, "column"}, {Line, "line"}};
}

QVariant Proxies::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const Vec &v = m_things[index.row()];
    switch (role) {
    case FileEntry: return v.file;
    case Label: return v.label;
    case Icon: return v.icon;
    case Address: return address(v.file);
    case Picture: return v.picture ? address(v.file) : QUrl();
    case Column: return v.spot.x();
    case Line: return v.spot.y();
    }
    return {};
}

void Proxies::load()
{
    if (m_watcher.directories().isEmpty())
        m_watcher.addPath(m_folder);
    QList<Vec> newer;
    QMimeDatabase types;
    auto files = QDir(m_folder).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot);
    QCollator based_on;
    based_on.setNumericMode(true);
    std::stable_sort(files.begin(), files.end(), [&](const QFileInfo &a, const QFileInfo &b) { return a.isDir() != b.isDir() ? a.isDir() : based_on.compare(a.fileName(), b.fileName()) < 0; });
    for (const QFileInfo &f : std::as_const(files)) {
        Vec v{f.fileName(), f.fileName(), {}, false, {}};
        if (f.isDir()) {
            v.icon = u"folder"_s;
        } else if (f.suffix() == "desktop"_L1 && KDesktopFile::isDesktopFile(f.filePath())) {
            const KDesktopFile d(f.filePath());
            v.label = d.readName().isEmpty() ? f.completeBaseName() : d.readName();
            v.icon = d.readIcon();
        } else {
            const auto t = types.mimeTypeForFile(f, QMimeDatabase::MatchExtension);
            v.icon = t.iconName();
            v.picture = t.name().startsWith("image/"_L1) && f.size() < 30'000'000;
        }
        newer << v;
    }
    // Existing items stay in place, a new file must not shift others
    bool change = false;
    if (m_knownGrid)
        for (const Vec &v : std::as_const(m_things))
            if (!m_spots.contains(v.file)) {
                m_spots.insert(v.file, v.spot);
                change = true;
            }
    beginResetModel();
    m_things = newer;
    arrange();
    endResetModel();
    if (change)
        save();
    Q_EMIT countEdited();
}

void Proxies::arrange()
{
    QSet<QPoint> taken;
    QList<Vec *> withoutLocation;
    for (Vec &v : m_things) {
        const auto m = m_spots.constFind(v.file);
        if (m != m_spots.cend() && m->x() >= 0 && m->y() >= 0 && m->x() < m_columnCount && m->y() < m_lineCount && !taken.contains(*m)) {
            v.spot = *m;
            taken.insert(*m);
        } else {
            withoutLocation << &v;
        }
    }
    int i = 0;
    for (Vec *v : std::as_const(withoutLocation)) {
        while (i < m_columnCount * m_lineCount && taken.contains({i / m_lineCount, i % m_lineCount}))
            ++i;
        // Full: stack in the last cell rather than go off screen
        const int k = std::min(i, m_columnCount * m_lineCount - 1);
        v->spot = {k / m_lineCount, k % m_lineCount};
        taken.insert(v->spot);
    }
}

void Proxies::setGrid(int column_count, int line_count)
{
    column_count = std::max(1, column_count);
    line_count = std::max(1, line_count);
    if (column_count == m_columnCount && line_count == m_lineCount)
        return;
    m_columnCount = column_count;
    m_lineCount = line_count;
    m_knownGrid = true;
    arrange();
    if (!m_things.isEmpty())
        Q_EMIT dataChanged(index(0), index(count() - 1), {Column, Line});
}

void Proxies::relocate(const QStringList &files, int dx, int dy)
{
    if (!dx && !dy)
        return;
    QSet<QPoint> taken;
    for (const Vec &v : std::as_const(m_things))
        if (!files.contains(v.file))
            taken.insert(v.spot);
    for (Vec &v : m_things) {
        if (!files.contains(v.file))
            continue;
        const QPoint goal(std::clamp(v.spot.x() + dx, 0, m_columnCount - 1), std::clamp(v.spot.y() + dy, 0, m_lineCount - 1));
        QPoint best = v.spot;
        int farthest = INT_MAX;
        for (int x = 0; x < m_columnCount; ++x)
            for (int y = 0; y < m_lineCount; ++y)
                if (const int d = (x - goal.x()) * (x - goal.x()) + (y - goal.y()) * (y - goal.y()); d < farthest && !taken.contains({x, y})) {
                    farthest = d;
                    best = {x, y};
                }
        v.spot = best;
        taken.insert(best);
    }
    // From the first move all icons hold their places, or others would reshuffle
    for (const Vec &v : std::as_const(m_things))
        if (files.contains(v.file) || !m_spots.contains(v.file))
            m_spots.insert(v.file, v.spot);
    Q_EMIT dataChanged(index(0), index(count() - 1), {Column, Line});
    save();
}

void Proxies::arrangeIcons()
{
    m_spots.clear();
    arrange();
    if (!m_things.isEmpty())
        Q_EMIT dataChanged(index(0), index(count() - 1), {Column, Line});
    save();
}

void Proxies::watchJob(KJob *work)
{
    connect(work, &KJob::result, this, [this](KJob *j) { if (j->error() && j->error() != KJob::KilledJobError) Q_EMIT error(j->errorString()); });
}

static QList<QUrl> addresses(const Proxies *z, const QStringList &files)
{
    QList<QUrl> a;
    for (const QString &s : files)
        a << z->address(s);
    return a;
}

void Proxies::open_up(const QStringList &files)
{
    for (const QUrl &a : addresses(this, files)) {
        KJob *j = opening(a);
        watchJob(j);
        j->start();
    }
}

void Proxies::toTrash(const QStringList &files)
{
    if (files.isEmpty())
        return;
    auto *j = KIO::trash(addresses(this, files), KIO::HideProgressInfo);
    watchJob(j);
}

void Proxies::copy(const QStringList &files, bool cutOut)
{
    if (files.isEmpty())
        return;
    auto *d = new QMimeData;
    const auto a = addresses(this, files);
    d->setUrls(a);
    d->setData(u"application/x-kde-cutselection"_s, cutOut ? "1" : "0");
    QByteArray gnome = cutOut ? "cut" : "copy";
    for (const QUrl &u : a)
        gnome += "\n" + u.toEncoded();
    d->setData(u"x-special/gnome-copied-files"_s, gnome);
    QGuiApplication::clipboard()->setMimeData(d);
}

bool Proxies::clipboardHasFiles() const
{
    const auto *d = QGuiApplication::clipboard()->mimeData();
    return d && d->hasUrls();
}

void Proxies::insert()
{
    const auto *d = QGuiApplication::clipboard()->mimeData();
    if (!d || !d->hasUrls())
        return;
    const bool cutOut = d->data(u"application/x-kde-cutselection"_s).startsWith('1') || d->data(u"x-special/gnome-copied-files"_s).startsWith("cut");
    receive(d->urls(), cutOut);
    if (cutOut)
        QGuiApplication::clipboard()->clear();
}

void Proxies::receive(const QList<QUrl> &a, bool shouldRelocate)
{
    QList<QUrl> foreign;
    for (const QUrl &u : a)
        if (!shouldRelocate || u.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash) != QUrl::fromLocalFile(m_folder))
            foreign << u;
    if (foreign.isEmpty())
        return;
    const QUrl goal = QUrl::fromLocalFile(m_folder);
    auto *j = shouldRelocate ? KIO::move(foreign, goal, KIO::HideProgressInfo) : KIO::copy(foreign, goal, KIO::HideProgressInfo);
    j->setAutoRename(true);
    watchJob(j);
}

QString Proxies::newFolder()
{
    const QDir d(m_folder);
    QString name = tr("New folder");
    for (int i = 2; d.exists(name); ++i)
        name = tr("New folder") + u" %1"_s.arg(i);
    if (!d.mkdir(name)) {
        Q_EMIT error(tr("The folder couldn't be created."));
        return {};
    }
    load();
    return name;
}

QString Proxies::rename(const QString &file, const QString &newer)
{
    const QString n = newer.trimmed();
    if (n.isEmpty() || n == file)
        return {};
    if (n.contains(u'/') || n == "."_L1 || n == ".."_L1)
        return tr("A name can't contain a slash.");
    const QDir d(m_folder);
    if (QFileInfo(d.filePath(n)).exists() || QFileInfo(d.filePath(n)).isSymLink())
        return tr("“%1” is already here.").arg(n);
    if (!QFile::rename(d.filePath(file), d.filePath(n)))
        return tr("The name couldn't be changed.");
    if (m_spots.contains(file)) {
        m_spots.insert(n, m_spots.take(file));
        // Only positions of listed files are saved, the new name must be listed first
        load();
        save();
    } else {
        load();
    }
    return {};
}

void Proxies::setWidgets(const QVariantList &newer)
{
    m_widgets = newer;
    Q_EMIT widgetsEdited();
    save();
}

void Proxies::showFolder() const { (new KIO::OpenUrlJob(QUrl::fromLocalFile(m_folder)))->start(); }

void Proxies::save() const
{
    QJsonObject o;
    for (const Vec &v : m_things)
        if (const auto m = m_spots.constFind(v.file); m != m_spots.cend())
            o.insert(v.file, QJsonArray{m->x(), m->y()});
    QDir().mkpath(QFileInfo(m_memory).path());
    QSaveFile f(m_memory);
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(QJsonObject{{u"version"_s, 1}, {u"icons"_s, o}, {u"widgets"_s, QJsonArray::fromVariantList(m_widgets)}}).toJson()) < 0 || !f.commit())
        qWarning("Cannot save icon positions: %s", qUtf8Printable(f.errorString()));
}
