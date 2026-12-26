// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "cleanup.h"
#include "beside.h"
#include <KIO/EmptyTrashJob>
#include <KIO/OpenUrlJob>
#include <QDir>
#include <QStandardPaths>
#include <algorithm>
#include <filesystem>
#include <fts.h>
#include <set>
#include <sys/stat.h>

using namespace Qt::StringLiterals;
using P = QStandardPaths;

static QString trashFolder() { return P::writableLocation(P::GenericDataLocation) + u"/Trash"_s; }
static QString previewFolder() { return P::writableLocation(P::GenericCacheLocation) + u"/thumbnails"_s; }

qint64 Cleanup::extent(const QStringList &paths, const std::atomic_bool &stop)
{
    QList<QByteArray> c;
    for (const auto &s : paths)
        c << QFile::encodeName(s);
    std::vector<char *> v;
    for (auto &s : c)
        v.push_back(s.data());
    v.push_back(nullptr);
    if (v.size() == 1)
        return 0;
    qint64 total = 0;
    std::set<std::pair<dev_t, ino_t>> seen;
    FTS *f = fts_open(v.data(), FTS_PHYSICAL | FTS_XDEV | FTS_NOCHDIR, nullptr);
    if (!f)
        return 0;
    while (const FTSENT *e = fts_read(f)) {
        if (stop)
            break;
        // A directory comes again on leaving; unreadable entries have no stat data
        if (e->fts_info == FTS_DP || e->fts_info == FTS_NS || e->fts_info == FTS_ERR)
            continue;
        const auto *s = e->fts_statp;
        if (!S_ISDIR(s->st_mode) && s->st_nlink > 1 && !seen.emplace(s->st_dev, s->st_ino).second)
            continue;
        total += qint64(s->st_blocks) * 512;
    }
    fts_close(f);
    return total;
}

bool Cleanup::emptyOut(const QString &folder)
{
    namespace fs = std::filesystem;
    std::error_code e;
    const fs::path p(QFile::encodeName(folder).toStdString());
    const auto status = fs::symlink_status(p, e);
    if (status.type() == fs::file_type::not_found)
        return true;
    if (status.type() != fs::file_type::directory)
        return false;
    bool success = true;
    for (fs::directory_iterator i(p, e), end; !e && i != end; i.increment(e)) {
        std::error_code error;
        fs::remove_all(i->path(), error);
        success &= !error;
    }
    return success && !e;
}

void Cleanup::compute()
{
    cease();
    const auto stop = m_stopFlag = std::make_shared<std::atomic_bool>(false);
    const QString home_place = QDir::homePath();
    QList<QStringList> paths;
    QStringList known;
    m_folders.clear();
    m_trash = m_previews = -1;
    const auto add = [&](const QString &kind, const QString &label, const QString &path, const QStringList &co) {
        m_folders << QVariantMap{{u"kind"_s, kind}, {u"label"_s, label}, {u"path"_s, path}, {u"extent"_s, -1.0}};
        paths << co;
    };
    struct stat homeDevice, here;
    const bool vim = stat(QFile::encodeName(home_place).constData(), &homeDevice) == 0;
    for (auto kde : {P::DocumentsLocation, P::PicturesLocation, P::MusicLocation, P::MoviesLocation, P::DownloadLocation, P::DesktopLocation}) {
        const QString c = QDir::cleanPath(P::writableLocation(kde));
        // Another disk does not count into used space
        if (c == home_place || known.contains(c) || !vim || stat(QFile::encodeName(c).constData(), &here) != 0 || here.st_dev != homeDevice.st_dev)
            continue;
        known << c;
        // A link to a folder would otherwise count as empty
        add(u"folder"_s, QFileInfo(c).fileName(), c, {QFileInfo(c).canonicalFilePath()});
    }
    QStringList others, dismissed;
    const QString trash = trashFolder(), previews = previewFolder();
    for (const auto &f : QDir(home_place).entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot))
        if (!known.contains(f.filePath()))
            (f.fileName().startsWith(u'.') ? dismissed : others) << f.filePath();
    if (!others.isEmpty())
        add(u"others"_s, {}, home_place, others);
    add(u"dismissed"_s, {}, {}, dismissed);
    // Trash and thumbnails have own rows, not counted again; they may be outside home
    QStringList apart;
    for (const auto &z : {trash, previews})
        if (z.startsWith(home_place + u"/."_s))
            apart << z;
    Q_EMIT changed();

    auto remaining = std::make_shared<qsizetype>(paths.size());
    beside(this, [=] { return std::pair(extent({trash}, *stop), extent({previews}, *stop)); }, [=, this](std::pair<qint64, qint64> v) {
        if (*stop)
            return;
        const auto je = [](const QString &s) { return !QDir(s).isEmpty(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot); };
        m_trash = je(trash + u"/files"_s) ? v.first : 0;
        m_previews = je(previews) ? v.second : 0;
        Q_EMIT changed();
    });
    for (int i = 0; i < paths.size(); ++i)
        beside(this, [=, co = paths[i]] {
            const bool hiddenOne = i == paths.size() - 1;
            return extent(co, *stop) - (hiddenOne ? extent(apart, *stop) : 0);
        }, [=, this](qint64 v) {
            if (*stop)
                return;
            auto m = m_folders[i].toMap();
            m[u"extent"_s] = double(std::max<qint64>(0, v));
            m_folders[i] = m;
            if (--*remaining == 0)
                std::stable_sort(m_folders.begin(), m_folders.end(), [](const QVariant &a, const QVariant &b) { return a.toMap()[u"extent"_s].toDouble() > b.toMap()[u"extent"_s].toDouble(); });
            Q_EMIT changed();
        });
}

void Cleanup::done(const QString &error)
{
    m_cleaningUp = false;
    m_error = error;
    compute();
    Q_EMIT cleanedUp();
}

void Cleanup::emptyTrash()
{
    if (m_cleaningUp)
        return;
    m_cleaningUp = true;
    Q_EMIT changed();
    // Via KDE, so trash on mounted disks is emptied too and programs are notified
    auto *job = KIO::emptyTrash();
    job->setUiDelegate(nullptr);
    connect(job, &KJob::result, this, [this, job] { done(job->error() ? tr("Some files in the trash couldn't be deleted.") : QString()); });
}

void Cleanup::erasePreviews()
{
    if (m_cleaningUp)
        return;
    m_cleaningUp = true;
    Q_EMIT changed();
    beside(this, [] { return emptyOut(previewFolder()); }, [this](bool yes) { done(yes ? QString() : tr("Some previews couldn't be deleted.")); });
}

void Cleanup::open_up(const QString &path)
{
    (new KIO::OpenUrlJob(QUrl::fromLocalFile(path)))->start();
}

void Cleanup::openTrash() { (new KIO::OpenUrlJob(QUrl(u"trash:/"_s), u"inode/directory"_s))->start(); }
