// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "clipboard.h"
#include <KSystemClipboard>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImageReader>
#include <QLocale>
#include <QMimeData>
#include <QUrl>

using namespace Qt::StringLiterals;

ClipboardStore::ClipboardStore(const QString &folder, QObject *parent) : QAbstractListModel(parent), m_folder(folder)
{
    // Leftovers of a crashed shell, only our files are deleted
    QDir d(m_folder);
    for (const QString &s : d.entryList({u"clipboard-*.png"_s}, QDir::Files))
        d.remove(s);
    m_waitFor.setSingleShot(true);
    m_waitFor.setInterval(60);
    connect(&m_waitFor, &QTimer::timeout, this, &ClipboardStore::change);
    m_cleanup.setInterval(15 * 60 * 1000);
    connect(&m_cleanup, &QTimer::timeout, this, &ClipboardStore::restore);
}

ClipboardStore::~ClipboardStore()
{
    for (const Vec &v : std::as_const(m_things))
        if (!v.picture.isEmpty())
            QFile::remove(v.picture);
}

void ClipboardStore::track()
{
    connect(KSystemClipboard::instance(), &KSystemClipboard::changed, this, [this](QClipboard::Mode m) {
        // Apps report one copy several times, read only the last
        if (m == QClipboard::Clipboard)
            m_waitFor.start();
    });
}

void ClipboardStore::change()
{
    // Read our own copied text directly, via the system the shell would deadlock on itself
    const QClipboard *ours = QGuiApplication::clipboard();
    const QMimeData *d = ours->ownsClipboard() ? ours->mimeData() : KSystemClipboard::instance()->mimeData(QClipboard::Clipboard);
    if (QMimeData *back = receive(d))
        KSystemClipboard::instance()->setMimeData(back, QClipboard::Clipboard);
}

QMimeData *ClipboardStore::receive(const QMimeData *d)
{
    if (!d || d->formats().isEmpty()) {
        if (m_latest.isEmpty())
            return nullptr;
        auto *back = new QMimeData;
        for (auto i = m_latest.cbegin(); i != m_latest.cend(); ++i)
            back->setData(i.key(), i.value());
        return back;
    }
    m_latest.clear();
    // Agreed password manager marker
    if (d->hasFormat(u"x-kde-passwordManagerHint"_s) && d->data(u"x-kde-passwordManagerHint"_s) == "secret")
        return nullptr;
    const QStringList formats = d->formats();
    qsizetype total = 0;
    for (const QString &f : {u"text/plain;charset=utf-8"_s, u"text/plain"_s, u"text/html"_s, u"text/uri-list"_s, u"image/png"_s, u"x-special/gnome-copied-files"_s, u"application/x-kde-cutselection"_s}) {
        if (!formats.contains(f))
            continue;
        const QByteArray b = d->data(f);
        total += b.size();
        if (b.isEmpty() || total > MaxPicture)
            continue;
        m_latest.insert(f, b);
    }
    // Copied files are not kept in history, Stash is for those
    if (!m_history || d->hasFormat(u"text/uri-list"_s))
        return nullptr;
    const QString text = d->text();
    if (!text.trimmed().isEmpty()) {
        if (text.size() <= MaxText)
            insert({text, {}, {}, text.size() * 2, {}, {}}, {});
        return nullptr;
    }
    QByteArray png = m_latest.value(u"image/png"_s);
    if (png.isEmpty() && d->hasImage()) {
        const QImage o = qvariant_cast<QImage>(d->imageData());
        QBuffer b(&png);
        b.open(QIODevice::WriteOnly);
        o.save(&b, "PNG");
    }
    if (png.isEmpty() || png.size() > MaxPicture)
        return nullptr;
    QBuffer b(&png);
    b.open(QIODevice::ReadOnly);
    const QSize size = QImageReader(&b, "png").size();
    if (size.isValid())
        insert({{}, {}, QCryptographicHash::hash(png, QCryptographicHash::Sha256), png.size(), size, {}}, png);
    return nullptr;
}

void ClipboardStore::insert(Vec vec, const QByteArray &picture)
{
    const int pred = count();
    for (int i = 0; i < m_things.size(); ++i)
        if (m_things[i].text == vec.text && m_things[i].fingerprint == vec.fingerprint) {
            m_things[i].time = QDateTime::currentDateTimeUtc();
            if (i > 0) {
                beginMoveRows({}, i, i, {}, 0);
                m_things.move(i, 0);
                endMoveRows();
            }
            return;
        }
    if (!picture.isEmpty()) {
        QDir().mkpath(m_folder);
        vec.picture = m_folder + u"/clipboard-%1.png"_s.arg(++m_number);
        QFile f(vec.picture);
        if (!f.open(QIODevice::WriteOnly, QFileDevice::ReadOwner | QFileDevice::WriteOwner) || f.write(picture) != picture.size()) {
            f.remove();
            return;
        }
    }
    vec.time = QDateTime::currentDateTimeUtc();
    beginInsertRows({}, 0, 0);
    m_things.prepend(vec);
    endInsertRows();
    qsizetype total = 0;
    for (const Vec &v : std::as_const(m_things))
        total += v.extent;
    while (m_things.size() > Most || (total > MaxTotal && m_things.size() > 1)) {
        total -= m_things.last().extent;
        discard(int(m_things.size()) - 1);
    }
    if (pred != count())
        Q_EMIT countEdited();
}

void ClipboardStore::discard(int line)
{
    beginRemoveRows({}, line, line);
    const Vec v = m_things.takeAt(line);
    endRemoveRows();
    if (!v.picture.isEmpty())
        QFile::remove(v.picture);
}

void ClipboardStore::prune(const QDateTime &ted)
{
    const int pred = count();
    for (int i = int(m_things.size()) - 1; i >= 0; --i)
        if (m_things[i].time.secsTo(ted) > Hours * 3600)
            discard(i);
    if (pred != count())
        Q_EMIT countEdited();
}

void ClipboardStore::setHistory(bool yes)
{
    if (m_history == yes)
        return;
    m_history = yes;
    if (yes) {
        m_cleanup.start();
    } else {
        m_cleanup.stop();
        clear();
    }
}

void ClipboardStore::copy(int line)
{
    if (line < 0 || line >= m_things.size())
        return;
    auto *d = new QMimeData;
    const Vec &v = m_things[line];
    if (v.picture.isEmpty()) {
        d->setText(v.text);
    } else {
        QFile f(v.picture);
        if (f.open(QIODevice::ReadOnly))
            d->setData(u"image/png"_s, f.readAll());
    }
    KSystemClipboard::instance()->setMimeData(d, QClipboard::Clipboard);
}

void ClipboardStore::remove(int line)
{
    if (line < 0 || line >= m_things.size())
        return;
    discard(line);
    Q_EMIT countEdited();
}

void ClipboardStore::clear()
{
    if (m_things.isEmpty())
        return;
    while (!m_things.isEmpty())
        discard(int(m_things.size()) - 1);
    Q_EMIT countEdited();
}

QVariant ClipboardStore::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const Vec &v = m_things[index.row()];
    switch (role) {
    case Label: return v.picture.isEmpty() ? v.text.left(200).simplified() : tr("Picture %1 × %2").arg(v.size.width()).arg(v.size.height());
    case Description: return QLocale().toString(v.time.toLocalTime().time(), QLocale::ShortFormat);
    case Address: return v.picture.isEmpty() ? QUrl() : QUrl::fromLocalFile(v.picture);
    case Text: return v.text;
    case Picture: return v.picture.isEmpty() ? QUrl() : QUrl::fromLocalFile(v.picture);
    case Marker: return QString();
    case Pinned: return false;
    case Exists: return true;
    }
    return {};
}

QHash<int, QByteArray> ClipboardStore::roleNames() const
{
    return {{Label, "label"}, {Description, "description"}, {Address, "address"}, {Text, "text"}, {Picture, "picture"}, {Marker, "marker"}, {Pinned, "pinned"}, {Exists, "exists"}};
}
