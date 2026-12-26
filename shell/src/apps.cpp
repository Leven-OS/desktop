// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "apps.h"
#include "searching.h"
#include <KIO/ApplicationLauncherJob>
#include <KSycoca>
#include <QCollator>
#include <QSettings>
#include <QStandardPaths>
#include <algorithm>

using namespace Qt::StringLiterals;

App::App(QObject *parent)
    : QAbstractListModel(parent)
{
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, &App::load);
    load();
}

QString App::name(const QString &id, const QString &original)
{
    // Rename only KDE programs we have no own version of
    static const QHash<QString, const char *> ours{
        {u"org.kde.ark"_s, QT_TR_NOOP("Archives")},           {u"org.kde.kolourpaint"_s, QT_TR_NOOP("Drawing")},
        {u"org.kde.konsole"_s, QT_TR_NOOP("Terminal")},
        {u"systemsettings"_s, QT_TR_NOOP("Advanced system settings")},
    };
    const auto it = ours.constFind(id);
    return it == ours.constEnd() ? original : tr(*it);
}

bool App::inBackground(const KService::Ptr &s)
{
    static const QHash<QString, QString> ours{
        {u"org.kde.dolphin"_s, u"files"_s}, {u"org.kde.elisa"_s, u"player"_s}, {u"org.kde.gwenview"_s, u"photos"_s}, {u"org.kde.kate"_s, u"editor"_s}, {u"org.kde.kwrite"_s, u"editor"_s},
        {u"org.kde.kcalc"_s, u"calculator"_s}, {u"org.kde.okular"_s, u"pdf"_s}, {u"org.kde.spectacle"_s, u"screenshot"_s}, {u"org.kde.plasma-systemmonitor"_s, u"tasks"_s},
    };
    if (s->terminal())
        return true;
    const auto it = ours.constFind(s->desktopEntryName());
    return it != ours.constEnd() && KService::serviceByDesktopName(QStringLiteral(PROJECT_ID ".") + *it);
}

QStringList App::ids() const
{
    QStringList s;
    for (const auto &a : m_shown)
        s << a->desktopEntryName();
    return s;
}

static QString serviceName(const KService::Ptr &s) { return App::name(s->desktopEntryName(), s->name()); }

QString App::group(const QStringList &k)
{
    const auto ma = [&](std::initializer_list<QStringView> h) {
        return std::any_of(h.begin(), h.end(), [&](QStringView v) { return k.contains(v); });
    };
    if (ma({u"Game"})) return u"games"_s;
    if (ma({u"Office"})) return u"office"_s;
    if (ma({u"AudioVideo", u"Audio", u"Video", u"Graphics"})) return u"media"_s;
    if (ma({u"Network"})) return u"internet"_s;
    return u"tools"_s;
}

QString App::letter(const QString &name)
{
    // In Czech „ch“ is a separate letter
    const bool czech = QLocale().language() == QLocale::Czech;
    if (czech && name.startsWith("ch"_L1, Qt::CaseInsensitive)) return u"Ch"_s;
    if (name.isEmpty() || !name[0].isLetter()) return u"#"_s;
    const QChar p = name[0].toUpper();
    // C, R, S and Z with caron sort as separate letters, other accented ones do not
    return czech && u"ČŘŠŽ"_s.contains(p) ? QString(p) : Searching::simplify(QString(p)).toUpper();
}

void App::load()
{
    m_everything.clear();
    const auto allItems = KService::allServices();
    for (const auto &s : allItems) {
        if (s->isApplication() && !s->noDisplay() && s->showInCurrentDesktop() && !s->name().isEmpty())
            m_everything << s;
    }
    QCollator sorter{QLocale()};
    sorter.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(m_everything.begin(), m_everything.end(), [&](const auto &a, const auto &b) { return sorter.compare(serviceName(a), serviceName(b)) < 0; });
    selection();
}

// Local launch counts, nothing else is stored
static QSettings &launches()
{
    static QSettings s(QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + u"/"_s + QStringLiteral(PROJECT_ID) + u"/launches.ini"_s, QSettings::IniFormat);
    return s;
}

void App::selection()
{
    beginResetModel();
    m_shown.clear();
    m_promoted = 0;
    if (m_chosen) {
        for (const QString &id : std::as_const(m_onlyKind)) {
            const auto it = std::find_if(m_everything.cbegin(), m_everything.cend(), [&](const auto &s) { return s->desktopEntryName() == id; });
            if (it != m_everything.cend())
                m_shown << *it;
        }
    } else if (!m_searchField.trimmed().isEmpty()) {
        QList<QPair<int, KService::Ptr>> found;
        for (const auto &s : std::as_const(m_everything)) {
            const int b = Searching::matching(m_searchField, serviceName(s), QStringList{s->name(), s->genericName(), s->untranslatedName(), s->untranslatedGenericName()} + s->keywords());
            // A duplicate is found only by its own name
            if (b >= 4 && inBackground(s))
                continue;
            // A related word match offers a specific Settings page instead of the generic app
            const bool onlyRelated = b >= 4 && s->desktopEntryName() == QLatin1String(PROJECT_ID ".settings");
            if (b >= 0 && !onlyRelated)
                found.append({inBackground(s) ? b + 10 : b, s});
        }
        std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        for (const auto &n : std::as_const(found))
            m_shown << n.second;
    } else {
        if (m_frequent > 0 && m_category.isEmpty()) {
            QList<QPair<int, KService::Ptr>> c;
            for (const auto &s : std::as_const(m_everything))
                if (const int n = launches().value(s->desktopEntryName()).toInt(); n > 0)
                    c.append({n, s});
            std::stable_sort(c.begin(), c.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
            for (const auto &p : std::as_const(c))
                if (m_promoted < m_frequent) {
                    m_shown << p.second;
                    ++m_promoted;
                }
        }
        for (const auto &s : std::as_const(m_everything))
            if ((!inBackground(s) || launches().value(s->desktopEntryName()).toInt() > 0) && (m_category.isEmpty() || group(s->categories()) == m_category))
                m_shown << s;
    }
    endResetModel();
    Q_EMIT countEdited();
}

QVariant App::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const auto &s = m_shown[index.row()];
    switch (role) {
    case Id: return s->desktopEntryName();
    case Qt::DisplayRole:
    case Name: return serviceName(s);
    case Description: return s->genericName().isEmpty() ? s->comment() : s->genericName();
    case Marker: return s->icon();
    case Partition:
        if (!m_searchField.trimmed().isEmpty() || m_chosen)
            return QString();
        return index.row() < m_promoted ? tr("Most used") : letter(serviceName(s));
    }
    return {};
}

QHash<int, QByteArray> App::roleNames() const
{
    return {{Id, "ident"}, {Name, "name"}, {Description, "description"}, {Marker, "marker"}, {Partition, "partition"}};
}

void App::setSearch(const QString &text)
{
    if (text == m_searchField) return;
    m_searchField = text;
    selection();
    Q_EMIT searchEdited();
}

void App::setCategory(const QString &category)
{
    if (category == m_category) return;
    m_category = category;
    selection();
    Q_EMIT categoryEdited();
}

void App::setOnly(const QStringList &ids)
{
    if (m_chosen && ids == m_onlyKind) return;
    m_chosen = true;
    m_onlyKind = ids;
    selection();
    Q_EMIT onlyEdited();
}

QVariantList App::letters() const
{
    QStringList abeceda{u"#"_s};
    for (char16_t c = u'A'; c <= u'Z'; ++c) {
        abeceda << QString(QChar(c));
        if (QLocale().language() != QLocale::Czech)
            continue;
        if (c == u'C') abeceda << u"Č"_s;
        else if (c == u'H') abeceda << u"Ch"_s;
        else if (c == u'R') abeceda << u"Ř"_s;
        else if (c == u'S') abeceda << u"Š"_s;
        else if (c == u'Z') abeceda << u"Ž"_s;
    }
    QHash<QString, int> kde;
    for (int i = m_shown.size() - 1; i >= m_promoted; --i)
        kde.insert(letter(serviceName(m_shown[i])), i);
    for (int i = m_promoted; i < m_shown.size(); ++i)
        if (const QString p = letter(serviceName(m_shown[i])); !abeceda.contains(p))
            abeceda << p;
    QVariantList v;
    for (const QString &p : std::as_const(abeceda))
        v << QVariantMap{{u"letter"_s, p}, {u"line"_s, kde.value(p, -1)}};
    return v;
}

bool App::launch(int line)
{
    if (line < 0 || line >= m_shown.size())
        return false;
    const QString id = m_shown[line]->desktopEntryName();
    launches().setValue(id, launches().value(id).toInt() + 1);
    auto *job = new KIO::ApplicationLauncherJob(m_shown[line]);
    connect(job, &KJob::result, this, [job] {
        if (job->error())
            qWarning("Could not start the app: %s", qUtf8Printable(job->errorString()));
    });
    job->start();
    return true;
}
