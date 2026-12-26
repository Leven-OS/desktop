// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "defaults.h"
#include <KApplicationTrader>
#include <KConfigGroup>
#include <KSharedConfig>
#include <KSycoca>
#include <QProcess>
#include <QSet>

using namespace Qt::StringLiterals;

namespace
{
struct Kind { QString id; const char *label; QStringList types; };
}

// The first type decides who is offered, the rest are set for apps that support them
static const QList<Kind> Kinds = {
    {u"web"_s, QT_TRANSLATE_NOOP("Defaults", "Web"), {u"x-scheme-handler/https"_s, u"x-scheme-handler/http"_s, u"text/html"_s, u"application/xhtml+xml"_s}},
    {u"mail"_s, QT_TRANSLATE_NOOP("Defaults", "Mail"), {u"x-scheme-handler/mailto"_s}},
    {u"pictures"_s, QT_TRANSLATE_NOOP("Defaults", "Pictures"), {u"image/jpeg"_s, u"image/png"_s, u"image/gif"_s, u"image/webp"_s, u"image/bmp"_s, u"image/tiff"_s, u"image/avif"_s, u"image/heif"_s, u"image/jxl"_s, u"image/svg+xml"_s}},
    {u"music"_s, QT_TRANSLATE_NOOP("Defaults", "Music"), {u"audio/mpeg"_s, u"audio/flac"_s, u"audio/ogg"_s, u"audio/x-vorbis+ogg"_s, u"audio/x-opus+ogg"_s, u"audio/mp4"_s, u"audio/aac"_s, u"audio/x-wav"_s, u"audio/vnd.wave"_s}},
    {u"video"_s, QT_TRANSLATE_NOOP("Defaults", "Video"), {u"video/mp4"_s, u"video/x-matroska"_s, u"video/webm"_s, u"video/quicktime"_s, u"video/vnd.avi"_s, u"video/x-msvideo"_s, u"video/mpeg"_s, u"video/ogg"_s}},
    {u"pdf"_s, QT_TRANSLATE_NOOP("Defaults", "PDF"), {u"application/pdf"_s}},
    {u"text"_s, QT_TRANSLATE_NOOP("Defaults", "Text"), {u"text/plain"_s, u"text/markdown"_s}},
    {u"archives"_s, QT_TRANSLATE_NOOP("Defaults", "Archives"), {u"application/zip"_s, u"application/x-7z-compressed"_s, u"application/x-tar"_s, u"application/x-compressed-tar"_s, u"application/x-xz-compressed-tar"_s, u"application/vnd.rar"_s}},
    {u"folders"_s, QT_TRANSLATE_NOOP("Defaults", "Folders"), {u"inode/directory"_s}},
    {u"terminal"_s, QT_TRANSLATE_NOOP("Defaults", "Terminal"), {}},
};

static KConfigGroup general() { return KSharedConfig::openConfig(u"kdeglobals"_s)->group(u"General"_s); }

Defaults::Defaults(QObject *parent) : QObject(parent)
{
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, &Defaults::build);
    build();
}

KService::List Defaults::menu(const QString &kind)
{
    for (const auto &d : Kinds)
        if (d.id == kind && !d.types.isEmpty())
            return KApplicationTrader::queryByMimeType(d.types.first(), [](const KService::Ptr &s) { return !s->noDisplay(); });
    return KApplicationTrader::query([](const KService::Ptr &s) { return !s->noDisplay() && s->categories().contains(u"TerminalEmulator"_s); });
}

KService::Ptr Defaults::picked(const QString &kind)
{
    if (kind == u"terminal"_s) {
        const auto s = KService::serviceByStorageId(general().readEntry("TerminalService", u"org.kde.konsole.desktop"_s));
        return s ? s : menu(kind).value(0);
    }
    for (const auto &d : Kinds)
        if (d.id == kind)
            return KApplicationTrader::preferredService(d.types.first());
    return {};
}

void Defaults::build()
{
    m_kinds.clear();
    for (const auto &d : Kinds) {
        QVariantList options;
        QSet<QString> seen;
        auto app = menu(d.id);
        const auto ted = picked(d.id);
        if (ted)
            app.prepend(ted);
        for (const auto &s : std::as_const(app))
            if (!seen.contains(s->storageId())) {
                seen << s->storageId();
                options << QVariantMap{{u"id"_s, s->storageId()}, {u"label"_s, s->name()}, {u"description"_s, s->genericName()}, {u"icon"_s, s->icon()}};
            }
        std::sort(options.begin(), options.end(), [](const QVariant &a, const QVariant &b) { return a.toMap()[u"label"_s].toString().localeAwareCompare(b.toMap()[u"label"_s].toString()) < 0; });
        m_kinds << QVariantMap{{u"id"_s, d.id}, {u"label"_s, tr(d.label)}, {u"app"_s, ted ? ted->storageId() : QString()}, {u"appTitle"_s, ted ? ted->name() : QString()},
                               {u"icon"_s, ted ? ted->icon() : QString()}, {u"menu"_s, options}};
    }
    Q_EMIT changed();
}

void Defaults::apply(const QString &kind, const QString &app)
{
    const auto s = KService::serviceByStorageId(app);
    if (!s)
        return;
    m_error.clear();
    if (kind == u"terminal"_s) {
        auto g = general();
        g.writeEntry("TerminalApplication", s->exec().section(u' ', 0, 0));
        g.writeEntry("TerminalService", s->storageId());
        if (!g.sync())
            m_error = tr("The settings couldn't be saved to the disk.");
        return build();
    }
    for (const auto &d : Kinds)
        if (d.id == kind)
            for (const auto &typ : d.types)
                if (typ == d.types.first() || s->hasMimeType(typ))
                    KApplicationTrader::setPreferredService(typ, s);
    if (kind == u"web"_s) {
        // KDE programs read the browser from here
        auto g = general();
        g.writeEntry("BrowserApplication", s->storageId());
        g.sync();
    }
    // The app database rebuilds in the background, databaseChanged reports completion
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, p, &QObject::deleteLater);
    connect(p, &QProcess::finished, this, &Defaults::build);
    p->start(u"kbuildsycoca6"_s, QStringList());
    for (auto &v : m_kinds)
        if (auto r = v.toMap(); r[u"id"_s] == kind) {
            r[u"app"_s] = s->storageId();
            r[u"appTitle"_s] = s->name();
            r[u"icon"_s] = s->icon();
            v = r;
        }
    Q_EMIT changed();
}
