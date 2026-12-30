// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "proxies.h"
#include <KDesktopFile>
#include <KIO/ApplicationLauncherJob>
#include <KIO/CopyJob>
#include <KService>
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
#include <QStandardPaths>
#include <QScreen>
#include <QSet>
#include <QStorageInfo>

using namespace Qt::StringLiterals;

Proxies::Proxies(const QString &folder, const QString &memory, QObject *parent) : QAbstractListModel(parent), m_folder(folder), m_memory(memory)
{
    QFile f(m_memory);
    if (f.open(QIODevice::ReadOnly)) {
        const auto everything = QJsonDocument::fromJson(f.readAll()).object();
        const auto o = everything.value(u"icons"_s).toObject();
        for (const auto &w : everything.value(u"widgets"_s).toArray())
            if (const QString kind = w[u"kind"_s].toString(); !span(kind).isEmpty()) {
                // Older files kept pixels from the right edge and the top
                const bool old = !w.toObject().contains(u"right"_s);
                m_widgets << Block{kind, w[u"text"_s].toString(), old ? qRound(w[u"r"_s].toInt() / 104.) : w[u"right"_s].toInt(), old ? qRound(w[u"y"_s].toInt() / 108.) : w[u"line"_s].toInt(), {}, w[u"screen"_s].toString(), {}};
            }
        for (auto i = o.begin(); i != o.end(); ++i)
            m_spots.insert(i.key(), {{i->toArray().at(0).toInt(), i->toArray().at(1).toInt()}, i->toArray().at(2).toString()});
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
    return {{FileEntry, "file"}, {Label, "label"}, {Icon, "icon"}, {Address, "address"}, {Picture, "picture"}, {Column, "column"}, {Line, "line"}, {Screen, "screen"}};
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
    case Screen: return v.screen;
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
        Vec v{f.fileName(), f.fileName(), {}, false, {}, {}};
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
    if (!m_grids.isEmpty())
        for (const Vec &v : std::as_const(m_things))
            if (!m_spots.contains(v.file)) {
                m_spots.insert(v.file, {v.spot, stored(v.screen)});
                change = true;
            }
    // Files arriving from a drop appear where it happened, not in the first free cell
    QStringList arrived;
    if (m_dropSpot.cell.x() >= 0)
        for (const Vec &v : std::as_const(newer))
            if (std::ranges::none_of(m_things, [&](const Vec &old) { return old.file == v.file; }))
                arrived << v.file;
    beginResetModel();
    m_things = newer;
    arrange();
    endResetModel();
    // One after another, each takes the free cell nearest to the drop
    for (const QString &file : std::as_const(arrived))
        place(file, m_dropSpot.cell, m_dropSpot.screen);
    if (change)
        save();
    Q_EMIT countEdited();
}

QSize Proxies::span(const QString &kind)
{
    static const QHash<QString, QSize> sizes{{u"clock"_s, {3, 2}}, {u"note"_s, {3, 2}}, {u"calendar"_s, {3, 3}}};
    return sizes.value(kind);
}

static QList<QPoint> cells(const QRect &r)
{
    QList<QPoint> a;
    for (int x = r.left(); x <= r.right(); ++x)
        for (int y = r.top(); y <= r.bottom(); ++y)
            a << QPoint(x, y);
    return a;
}

// Nearest block of free cells to the goal, empty if none
QRect Proxies::freeBlock(const QString &screen, const QSize &size, const QPoint &goal, const QSet<QPoint> &taken) const
{
    QRect best;
    int farthest = INT_MAX;
    for (int x = 0; x + size.width() <= grid(screen).width(); ++x)
        for (int y = 0; y + size.height() <= grid(screen).height(); ++y) {
            const int d = (x - goal.x()) * (x - goal.x()) + (y - goal.y()) * (y - goal.y());
            const QRect r(QPoint(x, y), size);
            if (d < farthest && std::ranges::none_of(cells(r), [&](const QPoint &p) { return taken.contains(p); })) {
                farthest = d;
                best = r;
            }
        }
    return best;
}

QSet<QPoint> Proxies::widgetCells(const QString &screen, int except) const
{
    QSet<QPoint> taken;
    for (int i = 0; i < m_widgets.size(); ++i)
        if (i != except && m_widgets[i].shownOn == screen)
            for (const QPoint &p : cells(m_widgets[i].area))
                taken.insert(p);
    return taken;
}

QSet<QPoint> Proxies::occupied(const QString &screen) const
{
    QSet<QPoint> taken = widgetCells(screen);
    for (const Vec &v : m_things)
        if (v.screen == screen)
            taken.insert(v.spot);
    return taken;
}

void Proxies::arrange()
{
    QHash<QString, QSet<QPoint>> taken;
    // Widgets first, they need whole blocks
    for (Block &w : m_widgets) {
        w.shownOn = shown(w.screen);
        const QSize size = span(w.kind), room = grid(w.shownOn);
        const QPoint wanted(room.width() - size.width() - w.right, w.line);
        w.area = freeBlock(w.shownOn, size, wanted, taken[w.shownOn]);
        if (w.area.isNull())
            w.area = QRect(QPoint(std::max(0, room.width() - size.width()), std::max(0, room.height() - size.height())), size);
        for (const QPoint &p : cells(w.area))
            taken[w.shownOn].insert(p);
    }
    QList<Vec *> withoutLocation;
    for (Vec &v : m_things) {
        const auto m = m_spots.constFind(v.file);
        v.screen = shown(m == m_spots.cend() ? QString() : m->screen);
        const QSize room = grid(v.screen);
        if (m != m_spots.cend() && m->cell.x() >= 0 && m->cell.y() >= 0 && m->cell.x() < room.width() && m->cell.y() < room.height() && !taken[v.screen].contains(m->cell)) {
            v.spot = m->cell;
            taken[v.screen].insert(m->cell);
        } else {
            withoutLocation << &v;
        }
    }
    QHash<QString, int> next;
    for (Vec *v : std::as_const(withoutLocation)) {
        const int columns = grid(v->screen).width(), lines = grid(v->screen).height();
        int &i = next[v->screen];
        while (i < columns * lines && taken[v->screen].contains({i / lines, i % lines}))
            ++i;
        // Full: stack in the last cell rather than go off screen
        const int k = std::min(i, columns * lines - 1);
        v->spot = {k / lines, k % lines};
        taken[v->screen].insert(v->spot);
    }
}

void Proxies::moved()
{
    if (!m_things.isEmpty())
        Q_EMIT dataChanged(index(0), index(count() - 1), {Column, Line, Screen});
    Q_EMIT widgetsEdited();
}

void Proxies::setPlacing(bool yes)
{
    if (m_placing == yes)
        return;
    m_placing = yes;
    Q_EMIT placingChanged();
}

void Proxies::setGrid(int column_count, int line_count, const QString &screen)
{
    const QSize size(std::max(1, column_count), std::max(1, line_count));
    if (m_grids.value(screen) == size)
        return;
    m_grids.insert(screen, size);
    arrange();
    moved();
}

void Proxies::dropGrid(const QString &screen)
{
    // A desktop rebuilt for a screen that stays must keep its grid
    for (const auto *s : QGuiApplication::screens())
        if (s->name() == screen)
            return;
    if (m_grids.remove(screen)) {
        arrange();
        moved();
    }
}

void Proxies::setMainScreen(const QString &screen)
{
    if (m_main == screen)
        return;
    m_main = screen;
    Q_EMIT mainScreenChanged();
    arrange();
    moved();
}

void Proxies::relocate(const QStringList &files, int dx, int dy, const QString &screen)
{
    const QString goalScreen = shown(screen);
    if (!dx && !dy && std::ranges::all_of(m_things, [&](const Vec &v) { return !files.contains(v.file) || v.screen == goalScreen; }))
        return;
    QSet<QPoint> taken = widgetCells(goalScreen);
    for (const Vec &v : std::as_const(m_things))
        if (!files.contains(v.file) && v.screen == goalScreen)
            taken.insert(v.spot);
    const QSize room = grid(goalScreen);
    setPlacing(true);
    for (Vec &v : m_things) {
        if (!files.contains(v.file))
            continue;
        const QPoint goal(std::clamp(v.spot.x() + dx, 0, room.width() - 1), std::clamp(v.spot.y() + dy, 0, room.height() - 1));
        const QRect r = freeBlock(goalScreen, {1, 1}, goal, taken);
        if (r.isNull())
            continue;
        v.spot = r.topLeft();
        v.screen = goalScreen;
        taken.insert(v.spot);
    }
    // From the first move all icons hold their places, or others would reshuffle
    for (const Vec &v : std::as_const(m_things))
        if (files.contains(v.file) || !m_spots.contains(v.file))
            m_spots.insert(v.file, {v.spot, stored(v.screen)});
    Q_EMIT dataChanged(index(0), index(count() - 1), {Column, Line, Screen});
    setPlacing(false);
    save();
}

void Proxies::arrangeIcons()
{
    // Each screen tidies its own icons, so only the screen is remembered
    m_spots.removeIf([](auto i) { return i->screen.isEmpty(); });
    for (auto &s : m_spots)
        s.cell = {-1, -1};
    arrange();
    moved();
    save();
}

QVariantList Proxies::widgets() const
{
    QVariantList a;
    for (const Block &w : m_widgets)
        a << QVariantMap{{u"kind"_s, w.kind}, {u"text"_s, w.text}, {u"column"_s, w.area.x()}, {u"line"_s, w.area.y()}, {u"columns"_s, w.area.width()}, {u"lines"_s, w.area.height()}, {u"screen"_s, w.shownOn}};
    return a;
}

bool Proxies::addWidget(const QString &kind, const QString &screen)
{
    const QSize size = span(kind);
    if (size.isEmpty())
        return false;
    const QString on = shown(screen);
    const QSet<QPoint> taken = occupied(on);
    const QSize room = grid(on);
    // Right column first, top down
    for (int x = room.width() - size.width(); x >= 0; --x)
        for (int y = 0; y + size.height() <= room.height(); ++y) {
            const QRect r(QPoint(x, y), size);
            if (std::ranges::none_of(cells(r), [&](const QPoint &p) { return taken.contains(p); })) {
                m_widgets << Block{kind, {}, room.width() - size.width() - x, y, r, stored(on), on};
                Q_EMIT widgetsEdited();
                save();
                return true;
            }
        }
    return false;
}

void Proxies::removeWidget(int i)
{
    if (i < 0 || i >= m_widgets.size())
        return;
    m_widgets.removeAt(i);
    Q_EMIT widgetsEdited();
    save();
}

QRect Proxies::widgetPlace(int i, int column, int line, const QString &screen) const
{
    if (i < 0 || i >= m_widgets.size())
        return {};
    const QString on = shown(screen);
    const bool stays = on == m_widgets[i].shownOn;
    QSet<QPoint> taken = occupied(on);
    if (stays)
        for (const QPoint &p : cells(m_widgets[i].area))
            taken.remove(p);
    const QRect r = freeBlock(on, m_widgets[i].area.size(), {column, line}, taken);
    // Without room on another screen the widget does not move there
    return r.isNull() && stays ? m_widgets[i].area : r;
}

void Proxies::moveWidget(int i, int column, int line, const QString &screen)
{
    const QRect r = widgetPlace(i, column, line, screen);
    if (r.isNull())
        return;
    // Icons hold their places, or unsaved ones would fill the gap left behind
    for (const Vec &v : std::as_const(m_things))
        if (!m_spots.contains(v.file))
            m_spots.insert(v.file, {v.spot, stored(v.screen)});
    m_widgets[i].area = r;
    m_widgets[i].shownOn = shown(screen);
    m_widgets[i].screen = stored(m_widgets[i].shownOn);
    m_widgets[i].right = grid(m_widgets[i].shownOn).width() - r.width() - r.x();
    m_widgets[i].line = r.y();
    setPlacing(true);
    Q_EMIT widgetsEdited();
    setPlacing(false);
    save();
}

void Proxies::setNote(int i, const QString &text)
{
    if (i < 0 || i >= m_widgets.size() || m_widgets[i].text == text)
        return;
    m_widgets[i].text = text;
    Q_EMIT widgetsEdited();
    save();
}

void Proxies::place(const QString &file, const QPoint &goal, const QString &screen)
{
    const QString on = shown(screen);
    QSet<QPoint> taken = widgetCells(on);
    for (const Vec &v : std::as_const(m_things))
        if (v.file != file && v.screen == on)
            taken.insert(v.spot);
    const QRect r = freeBlock(on, {1, 1}, goal, taken);
    if (r.isNull())
        return;
    for (const Vec &v : std::as_const(m_things))
        if (v.file != file && !m_spots.contains(v.file))
            m_spots.insert(v.file, {v.spot, stored(v.screen)});
    m_spots.insert(file, {r.topLeft(), stored(on)});
    for (Vec &v : m_things)
        if (v.file == file) {
            v.spot = r.topLeft();
            v.screen = on;
        }
    setPlacing(true);
    if (!m_things.isEmpty())
        Q_EMIT dataChanged(index(0), index(count() - 1), {Column, Line, Screen});
    setPlacing(false);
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

void Proxies::insert(const QString &screen)
{
    const auto *d = QGuiApplication::clipboard()->mimeData();
    if (!d || !d->hasUrls())
        return;
    const bool cutOut = d->data(u"application/x-kde-cutselection"_s).startsWith('1') || d->data(u"x-special/gnome-copied-files"_s).startsWith("cut");
    // Pasted files start at the top left of the desktop that was asked
    const bool elsewhere = shown(screen) != m_main;
    receive(d->urls(), cutOut, elsewhere ? 0 : -1, elsewhere ? 0 : -1, screen);
    if (cutOut)
        QGuiApplication::clipboard()->clear();
}

void Proxies::receive(const QList<QUrl> &a, bool shouldRelocate, int column, int line, const QString &screen)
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
    m_dropSpot = {{column, line}, stored(shown(screen))};
    connect(j, &KJob::result, this, [this] {
        load();
        m_dropSpot = {{-1, -1}, {}};
    });
    watchJob(j);
}

bool Proxies::relocates(const QList<QUrl> &a, const QString &destination, bool mayMove) const
{
    const auto k = QGuiApplication::queryKeyboardModifiers();
    if (!mayMove || (k & Qt::ControlModifier) || a.isEmpty() || !a.first().isLocalFile())
        return false;
    return (k & Qt::ShiftModifier) || QStorageInfo(a.first().toLocalFile()).device() == QStorageInfo(destination).device();
}

void Proxies::dropped(const QList<QUrl> &a, bool mayMove, int column, int line, const QString &screen)
{
    // Program entries of the system are shortcuts, never moved away
    const bool ours = std::ranges::all_of(a, [](const QUrl &u) { return !u.isLocalFile() || QFileInfo(u.toLocalFile()).isWritable(); });
    receive(a, ours && relocates(a, m_folder, mayMove), column, line, screen);
}

bool Proxies::takes(const QString &file) const
{
    const QFileInfo f(m_folder + u'/' + file);
    return f.isDir() || (f.suffix() == "desktop"_L1 && f.isExecutable() && KDesktopFile::isDesktopFile(f.filePath()));
}

bool Proxies::dropOnto(const QList<QUrl> &a, const QString &file, bool mayMove)
{
    if (!takes(file))
        return false;
    QList<QUrl> others = a;
    others.removeAll(address(file));
    if (others.isEmpty())
        return false;
    const QString target = m_folder + u'/' + file;
    if (QFileInfo(target).isDir()) {
        auto *j = relocates(others, target, mayMove) ? KIO::move(others, address(file), KIO::HideProgressInfo) : KIO::copy(others, address(file), KIO::HideProgressInfo);
        j->setAutoRename(true);
        watchJob(j);
    } else {
        auto *j = new KIO::ApplicationLauncherJob(KService::Ptr(new KService(target)));
        j->setUrls(others);
        watchJob(j);
        j->start();
    }
    return true;
}

bool Proxies::addShortcut(const QString &program, int column, int line, const QString &screen)
{
    const KService::Ptr s = KService::serviceByDesktopName(program);
    if (!s)
        return false;
    QString source = s->entryPath();
    if (!QDir::isAbsolutePath(source))
        source = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, source);
    const QString name = QFileInfo(source).fileName(), target = m_folder + u'/' + name;
    if (!QFile::exists(target) && !QFile::copy(source, target)) {
        Q_EMIT error(tr("The shortcut couldn't be created."));
        return false;
    }
    // The system file may be read only; executable marks a trusted shortcut
    QFile::setPermissions(target, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner | QFileDevice::ReadGroup | QFileDevice::ReadOther);
    load();
    if (column >= 0 && line >= 0)
        place(name, {column, line}, screen);
    return true;
}

QString Proxies::newFolder(const QString &screen)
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
    if (shown(screen) != m_main)
        place(name, {0, 0}, screen);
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

void Proxies::showFolder() const { (new KIO::OpenUrlJob(QUrl::fromLocalFile(m_folder)))->start(); }

void Proxies::save() const
{
    QJsonObject o;
    for (const Vec &v : m_things)
        if (const auto m = m_spots.constFind(v.file); m != m_spots.cend())
            o.insert(v.file, m->screen.isEmpty() ? QJsonArray{m->cell.x(), m->cell.y()} : QJsonArray{m->cell.x(), m->cell.y(), m->screen});
    QJsonArray widgets;
    for (const Block &w : m_widgets) {
        QJsonObject b{{u"kind"_s, w.kind}, {u"right"_s, w.right}, {u"line"_s, w.line}, {u"text"_s, w.text}};
        if (!w.screen.isEmpty())
            b.insert(u"screen"_s, w.screen);
        widgets << b;
    }
    QDir().mkpath(QFileInfo(m_memory).path());
    QSaveFile f(m_memory);
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(QJsonObject{{u"version"_s, 1}, {u"icons"_s, o}, {u"widgets"_s, widgets}}).toJson()) < 0 || !f.commit())
        qWarning("Cannot save icon positions: %s", qUtf8Printable(f.errorString()));
}
