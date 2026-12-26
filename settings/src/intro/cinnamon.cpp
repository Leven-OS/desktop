// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "cinnamon.h"
#include <KService>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

static QString ours(const char *app) { return QStringLiteral(PROJECT_ID) + u'.' + QLatin1StringView(app); }

// Mint's own apps are swapped for ours, others are kept if installed
static QStringList translate(const QStringList &files)
{
    static const QHash<QString, QString> standIns{{u"nemo"_s, ours("files")}, {u"org.x.editor"_s, ours("editor")}, {u"xed"_s, ours("editor")}, {u"xviewer"_s, ours("photos")},
        {u"xreader"_s, ours("pdf")}, {u"io.github.celluloid_player.Celluloid"_s, ours("player")}, {u"org.gnome.Calculator"_s, ours("calculator")}, {u"cinnamon-settings"_s, ours("settings")}};
    QStringList v;
    for (QString id : files) {
        if (id.endsWith(u".desktop"_s))
            id.chop(8);
        id = standIns.value(id, id);
        if (!v.contains(id) && KService::serviceByDesktopName(id))
            v << id;
    }
    return v;
}

static QStringList pinnedPanel()
{
    const QString settings = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    for (const QString &s : {settings + u"/cinnamon/spices"_s, QDir::homePath() + u"/.cinnamon/configs"_s}) {
        const auto files = QDir(s + u"/grouped-window-list@cinnamon.org"_s).entryInfoList({u"*.json"_s}, QDir::Files, QDir::Time);
        for (const auto &f : files) {
            QFile file(f.filePath());
            if (!file.open(QIODevice::ReadOnly))
                continue;
            QStringList v;
            const auto pole = QJsonDocument::fromJson(file.readAll()).object()[u"pinned-apps"_s].toObject()[u"value"_s].toArray();
            for (const auto &a : pole)
                v << a.toString();
            if (!v.isEmpty())
                return v;
        }
    }
    return {};
}

Cinnamon::Cinnamon(QObject *parent) : QObject(parent)
{
    m_panel = translate(pinnedPanel());
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p] { load(QString::fromUtf8(p->readAllStandardOutput())); p->deleteLater(); });
    connect(p, &QProcess::errorOccurred, p, [p](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) p->deleteLater(); });
    p->start(u"dconf"_s, {u"dump"_s, u"/org/cinnamon/"_s});
}

void Cinnamon::load(const QString &listing)
{
    // Output: [section] then key=value, texts in single or double quotes
    static const QRegularExpression text(u"'([^']*)'|\"([^\"]*)\""_s);
    QString partition;
    for (const auto &line : listing.split(u'\n')) {
        if (line.startsWith(u'['))
            partition = line.mid(1).chopped(1);
        QStringList values;
        for (const auto &m : text.globalMatch(line.section(u'=', 1)))
            values << m.captured(1) + m.captured(2);
        if (values.isEmpty())
            continue;
        if (partition == u"/"_s && line.startsWith(u"favorite-apps="_s))
            m_menu = translate(values);
        else if (partition == u"desktop/background"_s && line.startsWith(u"picture-uri="_s))
            if (const QUrl u(values.first()); u.isLocalFile() && QFileInfo(u.toLocalFile()).isReadable())
                m_wallpaper = u;
    }
    Q_EMIT changed();
}

QStringList Cinnamon::names() const
{
    QStringList v;
    for (const auto &id : m_panel + m_menu)
        if (const auto s = KService::serviceByDesktopName(id); s && !v.contains(s->name()))
            v << s->name();
    return v;
}
