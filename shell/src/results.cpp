// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "results.h"
#include "searching.h"
#include "leven-calculator-core/src/lib.rs.h"
#include <KIO/CommandLauncherJob>
#include <KSystemClipboard>
#include "opening.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMimeData>
#include <QMimeDatabase>
#include <QProcess>
#include <QRegularExpression>
#include <algorithm>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>

using namespace Qt::StringLiterals;

static constexpr int MaxPrograms = 8, MaxOptions = 3, MaxFiles = 6, MaxContents = 4;
static constexpr qint64 Validity = 20000;

Results::Results(QObject *parent)
    : QAbstractListModel(parent)
{
    m_backgroundMode.setMaxThreadCount(1);
    m_cleanup.setSingleShot(true);
    m_cleanup.setInterval(120000);
    connect(&m_cleanup, &QTimer::timeout, this, [this] { m_list.reset(); });
}

Results::~Results()
{
    ++m_order;
    m_backgroundMode.waitForDone();
}

void Results::setApps(App *a)
{
    if (a == m_app)
        return;
    if (m_app)
        m_app->disconnect(this);
    m_app = a;
    if (a)
        connect(a, &QAbstractItemModel::modelReset, this, &Results::again);
    again();
    Q_EMIT appsEdited();
}

static QString query(const App *a) { return a ? a->searchField().trimmed() : QString(); }

int Results::ofPrograms() const
{
    const int n = m_app ? m_app->rowCount() : 0;
    // A single letter matches almost everything, keep the full app list
    return query(m_app).size() < 2 ? n : std::min(n, MaxPrograms);
}

int Results::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : ofPrograms() + int(m_following.size()); }

QVariant Results::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const int n = ofPrograms();
    if (index.row() < n)
        return role == KindRole ? QVariant(Program) : m_app->data(m_app->index(index.row()), role);
    const Entry &p = m_following[index.row() - n];
    switch (role) {
    case App::Id: return p.ident;
    case Qt::DisplayRole:
    case App::Name: return p.name;
    case App::Description: return p.description;
    case App::Marker: return p.marker;
    case App::Partition: return p.kind == Choice ? tr("Settings") : p.kind == Count ? tr("Calculator") : p.kind == Contents ? tr("Inside documents") : tr("Files");
    case KindRole: return p.kind;
    }
    return {};
}

QHash<int, QByteArray> Results::roleNames() const
{
    return {{App::Id, "ident"}, {App::Name, "name"}, {App::Description, "description"}, {App::Marker, "marker"}, {App::Partition, "partition"}, {KindRole, "kind"}};
}

void Results::setWorking(bool yes)
{
    if (yes == m_working)
        return;
    m_working = yes;
    Q_EMIT workingEdited();
}

void Results::again()
{
    const QString d = query(m_app);
    ++m_order;
    beginResetModel();
    QList<Entry> files;
    if (d.size() >= 2) {
        const QStringList words = Searching::simplify(d).split(u' ');
        for (const Entry &p : std::as_const(m_following))
            if (p.kind == FileEntry && matching(words, p.name) >= 0)
                files << p;
    }
    m_following.clear();
    if (const auto p = core::quick(d.toStdString(), QLocale().decimalPoint() == u","_s ? ',' : '.'); p.je)
        m_following << Entry{Count, QString::fromStdString(std::string(p.bare)), QString::fromStdString(std::string(p.text)), tr("Copy"), u"accessories-calculator"_s};
    if (d.size() >= 2) {
        QList<QPair<int, const OptionItem *>> v;
        for (const OptionItem &m : std::as_const(m_choices))
            if (const int b = Searching::matching(d, m.label, {m.words, m.kde}); b >= 0 && (b < 3 || d.size() > 2))
                v.append({b, &m});
        std::stable_sort(v.begin(), v.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        for (const auto &[b, m] : std::as_const(v).first(std::min<qsizetype>(v.size(), MaxOptions)))
            m_following << Entry{Choice, m->page + u'/' + m->label, m->label, m->kde == m->label ? QString() : m->kde, u"preferences-system"_s};
    }
    m_following << files;
    endResetModel();
    if (d.size() >= 2)
        searchFiles();
    else
        setWorking(false);
}

void Results::searchFiles()
{
    setWorking(true);
    if (!m_list) {
        if (!m_loading)
            prepare();
        return;
    }
    const int order = m_order;
    m_backgroundMode.start([this, order, list = m_list, d = query(m_app)] {
        if (order != m_order)
            return;
        const QStringList paths = find(*list, d, MaxFiles);
        QStringList inside = findContents(d, MaxContents + MaxFiles);
        inside.removeIf([&](const QString &c) { return paths.contains(c); });
        inside = inside.first(std::min<qsizetype>(inside.size(), MaxContents));
        QMetaObject::invokeMethod(this, [this, order, paths, inside] {
            if (order != m_order)
                return;
            QList<Entry> newer;
            for (const QString &c : paths)
                newer << file(c, FileEntry);
            for (const QString &c : inside)
                newer << file(c, Contents);
            const auto first = std::find_if(m_following.cbegin(), m_following.cend(), [](const Entry &p) { return p.kind >= FileEntry; });
            const int od = int(first - m_following.cbegin()), n = ofPrograms();
            const bool allSame = std::equal(first, m_following.cend(), newer.cbegin(), newer.cend(), [](const Entry &a, const Entry &b) { return a.ident == b.ident && a.kind == b.kind; });
            if (!allSame) {
                if (od < m_following.size()) {
                    beginRemoveRows({}, n + od, n + int(m_following.size()) - 1);
                    m_following.resize(od);
                    endRemoveRows();
                }
                if (!newer.isEmpty()) {
                    beginInsertRows({}, n + od, n + od + int(newer.size()) - 1);
                    m_following << newer;
                    endInsertRows();
                }
            }
            setWorking(false);
        });
    });
}

Results::Entry Results::file(const QString &path, Kind kind) const
{
    const QFileInfo f(path);
    QString kde = QDir::home().relativeFilePath(f.path());
    kde = kde == u"."_s ? tr("Home") : kde.replace(u'/', u" › "_s);
    return {kind, path, f.fileName(), kde, f.isDir() ? u"folder"_s : QMimeDatabase().mimeTypeForFile(path, QMimeDatabase::MatchExtension).iconName()};
}

void Results::prepare()
{
    m_cleanup.start();
    if (!m_optionsWanted) {
        m_optionsWanted = true;
        // Only Settings has the index
        auto *p = new QProcess(this);
        connect(p, &QProcess::finished, this, [this, p] { loadOptions(p->readAllStandardOutput()); p->deleteLater(); });
        connect(p, &QProcess::errorOccurred, this, [p](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) p->deleteLater(); });
        p->start(u"leven-settings"_s, {u"--textLookup"_s});
    }
    const qint64 ted = QDateTime::currentMSecsSinceEpoch();
    if (m_loading || (m_list && ted - m_loaded < Validity))
        return;
    m_loading = true;
    m_backgroundMode.start([this] {
        auto s = std::make_shared<const List>(walk(QDir::homePath()));
        QMetaObject::invokeMethod(this, [this, s] {
            m_list = s;
            m_loaded = QDateTime::currentMSecsSinceEpoch();
            m_loading = false;
            if (query(m_app).size() >= 2)
                searchFiles();
        });
    });
}

void Results::loadOptions(const QByteArray &json)
{
    const auto pole = QJsonDocument::fromJson(json).array();
    m_choices.clear();
    for (const auto &v : pole) {
        const auto o = v.toObject();
        m_choices << OptionItem{o[u"page"_s].toString(), o[u"label"_s].toString(), o[u"words"_s].toString(), o[u"kde"_s].toString()};
    }
    if (query(m_app).size() >= 2)
        again();
}

bool Results::launch(int line)
{
    const int n = ofPrograms();
    if (line < 0 || line >= rowCount())
        return false;
    if (line < n)
        return m_app->launch(line);
    const Entry &p = m_following[line - n];
    if (p.kind == Count) {
        auto *m = new QMimeData;
        m->setText(p.ident);
        KSystemClipboard::instance()->setMimeData(m, QClipboard::Clipboard);
        return true;
    }
    if (p.kind == Choice) {
        auto *job = new KIO::CommandLauncherJob(u"leven-settings"_s, {p.ident});
        job->setDesktopName(QStringLiteral(PROJECT_ID ".settings"));
        job->start();
        return true;
    }
    opening(QUrl::fromLocalFile(p.ident))->start();
    return true;
}

void Results::openFolder(const QString &path) { (new KIO::OpenUrlJob(QUrl::fromLocalFile(QFileInfo(path).path())))->start(); }

Results::List Results::walk(const QString &root, int most)
{
    List s;
    s.folders << root;
    s.depths << 0;
    // Breadth-first, so nearby files are found first in large trees
    for (int i = 0; i < s.folders.size() && s.names.size() < most; ++i) {
        DIR *d = opendir(QFile::encodeName(s.folders[i]).constData());
        if (!d)
            continue;
        while (const dirent *z = readdir(d)) {
            if (z->d_name[0] == '.')
                continue;
            bool folder = z->d_type == DT_DIR;
            if (z->d_type == DT_UNKNOWN) {
                struct stat st;
                folder = fstatat(dirfd(d), z->d_name, &st, AT_SYMLINK_NOFOLLOW) == 0 && S_ISDIR(st.st_mode);
            }
            const QString name = QFile::decodeName(z->d_name);
            s.names << List::Name{i, folder, name};
            // Do not follow links, they may loop or reach the network
            if (folder && s.depths[i] < 12 && name != u"node_modules"_s) {
                s.folders << s.folders[i] + u'/' + name;
                s.depths << s.depths[i] + 1;
            }
        }
        closedir(d);
    }
    return s;
}

int Results::matching(const QStringList &words, const QString &name)
{
    const QString j = Searching::simplify(name);
    int worst = 0;
    for (const QString &s : words) {
        qsizetype i = j.indexOf(s);
        if (i < 0)
            return -1;
        int b = i == 0 ? (j.size() == s.size() || j[s.size()] == u'.' ? 0 : 1) : 3;
        for (; b == 3 && i > 0; i = j.indexOf(s, i + 1))
            if (!j[i - 1].isLetterOrNumber())
                b = 2;
        worst = std::max(worst, b);
    }
    return worst;
}

QStringList Results::find(const List &s, const QString &query, int most)
{
    struct FoundMatch { int matching, depth, len, kde; };
    QList<FoundMatch> n;
    const QStringList words = Searching::simplify(query).split(u' ', Qt::SkipEmptyParts);
    if (words.isEmpty())
        return {};
    for (int i = 0; i < s.names.size(); ++i)
        if (const int b = matching(words, s.names[i].name); b >= 0)
            n << FoundMatch{b, s.depths[s.names[i].folder], int(s.names[i].name.size()), i};
    std::sort(n.begin(), n.end(), [](const FoundMatch &a, const FoundMatch &b) { return std::tie(a.matching, a.depth, a.len, a.kde) < std::tie(b.matching, b.depth, b.len, b.kde); });
    QStringList paths;
    for (const FoundMatch &x : std::as_const(n)) {
        const auto &j = s.names[x.kde];
        const QString path = s.folders[j.folder] + u'/' + j.name;
        if (QFileInfo::exists(path))
            paths << path;
        if (paths.size() == most)
            break;
    }
    return paths;
}

QStringList Results::findContents(const QString &query, int most)
{
    // Letters and digits only: parentheses, colons and uppercase OR are special in Baloo
    static const QRegularExpression other(u"[^\\p{L}\\p{N}]+"_s);
    const QStringList words = Searching::simplify(query).split(other, Qt::SkipEmptyParts);
    // Two letters would match almost every document
    if (words.isEmpty() || std::none_of(words.begin(), words.end(), [](const QString &s) { return s.size() > 2; }))
        return {};
    // Separate process, so a corrupt index cannot crash the panel
    QProcess p;
    p.start(u"baloosearch6"_s, QStringList{u"-l"_s, QString::number(most * 3)} + words, QIODevice::ReadOnly);
    if (!p.waitForFinished(2000)) {
        p.kill();
        p.waitForFinished(500);
        return {};
    }
    QStringList paths;
    for (const QByteArray &line : p.readAllStandardOutput().split('\n'))
        if (const QString c = QString::fromUtf8(line); c.startsWith(u'/') && paths.size() < most && QFileInfo(c).isFile())
            paths << c;
    return paths;
}
