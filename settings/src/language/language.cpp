// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "language.h"
#include "beside.h"
#include <KConfigGroup>
#include <KCountry>
#include <KSharedConfig>
#include <QCollator>
#include <QDate>
#include <QFile>
#include <QLocale>
#include <QTime>
#include <algorithm>
#include <clocale>

using namespace Qt::StringLiterals;

static const Bus::Goal Locale1{u"org.freedesktop.locale1"_s, u"/org/freedesktop/locale1"_s, u"org.freedesktop.locale1"_s};
// Plasma helper: generates the locale, on Ubuntu also installs the translation package
static const Bus::Goal Helper{u"org.kde.localegenhelper"_s, u"/LocaleGenHelper"_s, u"org.kde.localegenhelper.LocaleGenHelper"_s};
// Without LC_MESSAGES, the language decides that
static constexpr const char *FormatKeys[] = {"LC_NUMERIC", "LC_TIME", "LC_MONETARY", "LC_MEASUREMENT", "LC_PAPER", "LC_ADDRESS", "LC_NAME", "LC_TELEPHONE"};

static KSharedConfig::Ptr file() { return KSharedConfig::openConfig(u"plasma-localerc"_s, KConfig::NoGlobals); }
// cs_CZ.UTF-8 -> cs_CZ
static QString withoutEncoding(const QString &s) { return s.section(u'.', 0, 0); }
static QString withEncoding(const QString &code)
{
    // sr_RS@latin -> sr_RS.UTF-8@latin
    const qsizetype z = code.indexOf(u'@');
    return z < 0 ? code + u".UTF-8"_s : code.left(z) + u".UTF-8"_s + code.mid(z);
}

Language::Language(QObject *parent) : QObject(parent)
{
    load();
    Bus::watch(this, Locale1.service, [this](bool isHere) {
        // locale1 exits when idle, that is not an outage
        if (isHere)
            loadSystem();
    });
    auto s = QDBusConnection::systemBus();
    s.connect(Locale1.service, Locale1.path, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s, this, SLOT(loadSystem()));
    s.connect(Helper.service, Helper.path, Helper.iface, u"success"_s, this, SLOT(ready()));
    s.connect(Helper.service, Helper.path, Helper.iface, u"error"_s, this, SLOT(notReady(QString)));

    beside(this, [] {
        QVariantList everything;
        QFile f(u"/usr/share/i18n/SUPPORTED"_s);
        QStringList codes;
        if (f.open(QIODevice::ReadOnly))
            while (!f.atEnd()) {
                const QString line = QString::fromLatin1(f.readLine()).trimmed();
                const QString code = line.section(u' ', 0, 0);
                if (line.endsWith(" UTF-8"_L1) && !code.startsWith("C."_L1))
                    codes << QString(code).remove(u".UTF-8"_s);
            }
        const QString ted = withoutEncoding(QString::fromLocal8Bit(qgetenv("LANG")));
        if (codes.isEmpty() && ted.contains(u'_'))
            codes << ted;
        codes.removeDuplicates();
        for (const auto &k : std::as_const(codes)) {
            const QLocale l(k);
            // Skip what Qt does not know, other programs could not name or format it
            if (l.language() == QLocale::C || l.name().section(u'_', 0, 0) != k.section(u'_', 0, 0) || k.contains(u'@'))
                continue;
            const auto assignedLocale = newlocale(LC_ALL_MASK, withEncoding(k).toLatin1().constData(), nullptr);
            everything << QVariantMap{{u"id"_s, k}, {u"label"_s, label(k)}, {u"description"_s, KCountry::fromAlpha2(k.section(u'_', 1)).name()}, {u"finished"_s, assignedLocale != nullptr}};
            if (assignedLocale)
                freelocale(assignedLocale);
        }
        QCollator sorting;
        sorting.setCaseSensitivity(Qt::CaseInsensitive);
        std::sort(everything.begin(), everything.end(), [&](const QVariant &a, const QVariant &b) {
            const auto x = a.toMap(), y = b.toMap();
            return x[u"finished"_s] != y[u"finished"_s] ? x[u"finished"_s].toBool() : sorting.compare(x[u"label"_s].toString(), y[u"label"_s].toString()) < 0;
        });
        return everything;
    }, [this](const QVariantList &everything) {
        m_languages = everything;
        Q_EMIT listLoaded();
        Q_EMIT changed();
    });
}

QString Language::label(const QString &code)
{
    const QLocale l(code);
    QString n = l.nativeLanguageName();
    const QString country = l.nativeTerritoryName();
    if (n.isEmpty())
        return code;
    n[0] = n[0].toUpper();
    return country.isEmpty() ? n : u"%1 (%2)"_s.arg(n, country);
}

void Language::load()
{
    file()->reparseConfiguration();
    const auto g = file()->group(u"Formats"_s);
    const QString desktop = QString::fromLocal8Bit(qgetenv("LANG"));
    m_language = withoutEncoding(g.readEntry("LANG", desktop));
    m_formats = withoutEncoding(g.readEntry("LC_TIME", g.readEntry("LANG", qEnvironmentVariable("LC_TIME", desktop))));
    m_separateFormats.clear();
    for (const char *k : {"LC_TIME", "LC_NUMERIC", "LC_MONETARY", "LC_MEASUREMENT", "LC_PAPER"}) {
        const QString key = QString::fromLatin1(k);
        m_separateFormats[key] = withoutEncoding(g.readEntry(k, m_formats));
    }
    Q_EMIT changed();
}

int Language::separateFormatChanges() const
{
    int n = 0;
    for (const auto &v : m_separateFormats)
        if (v.toString() != m_formats)
            n++;
    return n;
}

void Language::setFormatKey(const QString &key, const QString &code)
{
    static const QStringList allowed{u"LC_TIME"_s, u"LC_NUMERIC"_s, u"LC_MONETARY"_s, u"LC_MEASUREMENT"_s, u"LC_PAPER"_s};
    if (!allowed.contains(key))
        return;
    prepare(code, [=, this] {
        auto g = file()->group(u"Formats"_s);
        if (code == m_language && m_formats == m_language)
            g.deleteEntry(key);
        else
            g.writeEntry(key, withEncoding(code));
        m_error = file()->sync() ? QString() : tr("The settings couldn't be saved to the disk.");
        load();
    });
}

void Language::resetSeparateFormats()
{
    auto g = file()->group(u"Formats"_s);
    for (const char *k : {"LC_TIME", "LC_NUMERIC", "LC_MONETARY", "LC_MEASUREMENT", "LC_PAPER"})
        if (m_formats == m_language)
            g.deleteEntry(k);
        else
            g.writeEntry(k, withEncoding(m_formats));
    m_error = file()->sync() ? QString() : tr("The settings couldn't be saved to the disk.");
    load();
}

void Language::loadSystem()
{
    Bus::read(this, Locale1, [this](const QVariantMap &v, bool success) {
        m_systemRunning = success;
        m_systemLanguage.clear();
        for (const auto &r : v[u"Locale"_s].toStringList())
            if (r.startsWith("LANG="_L1))
                m_systemLanguage = withoutEncoding(r.mid(5));
        Q_EMIT changed();
    });
}

QString Language::demo() const
{
    const QLocale l(m_formats);
    return u"%1   %2   %3   %4"_s.arg(l.toString(QDate::currentDate(), QLocale::ShortFormat), l.toString(QTime::currentTime(), QLocale::ShortFormat), l.toString(1234.56, 'f', 2), l.toCurrencyString(1234.5));
}

bool Language::waitingForSignIn() const
{
    const QString desktop = qEnvironmentVariable("LANG");
    return m_language != withoutEncoding(desktop) || m_formats != withoutEncoding(qEnvironmentVariable("LC_TIME", desktop));
}

bool Language::finished(const QString &code) const
{
    return std::any_of(m_languages.cbegin(), m_languages.cend(), [&](const QVariant &j) { const auto r = j.toMap(); return r[u"id"_s] == code && r[u"finished"_s].toBool(); });
}

void Language::setLanguage(const QString &code)
{
    const QString formats = m_formats == m_language ? code : m_formats;
    prepare(code, [=, this] { save(code, formats); });
}

void Language::setFormats(const QString &code) { prepare(code, [=, this] { save(m_language, code); }); }

void Language::prepare(const QString &code, const std::function<void()> &then)
{
    if (m_working)
        return;
    m_error.clear();
    if (finished(code))
        return then();
    m_working = true;
    m_then = [=, this] {
        for (auto &j : m_languages)
            if (auto r = j.toMap(); r[u"id"_s] == code) {
                r[u"finished"_s] = true;
                j = r;
            }
        Q_EMIT listLoaded();
        then();
    };
    Q_EMIT changed();
    Bus::call(this, Helper, u"enableLocales"_s, {QStringList{code}}, [this](const QDBusMessage &o) {
        // The result comes by signal, the reply only says it started
        if (Bus::failed(o) && m_working)
            notReady(Bus::serviceMissing(o) ? tr("This system can't add languages here.") : Bus::proc(o));
    });
}

void Language::ready()
{
    if (!m_working)
        return;
    m_working = false;
    if (const auto p = std::exchange(m_then, {}))
        p();
    Q_EMIT changed();
}

void Language::notReady(const QString &proc)
{
    if (!m_working)
        return;
    m_working = false;
    m_then = {};
    m_error = tr("The language couldn't be added.") + u' ' + proc;
    Q_EMIT changed();
}

void Language::save(const QString &language, const QString &formats)
{
    auto g = file()->group(u"Formats"_s);
    g.writeEntry("LANG", withEncoding(language));
    for (const char *k : FormatKeys) {
        const QString key = QString::fromLatin1(k);
        const QString cur = m_separateFormats.value(key).toString();
        // Preserve individual overrides unless they previously matched the shared format region
        if (!cur.isEmpty() && cur != m_formats)
            continue;
        if (formats == language)
            g.deleteEntry(k);
        else
            g.writeEntry(k, withEncoding(formats));
    }
    // Translations use short codes, only a few languages have country variants
    static const QStringList byCountry{u"pt_BR"_s, u"zh_CN"_s, u"zh_TW"_s, u"zh_HK"_s, u"en_GB"_s, u"en_US"_s};
    file()->group(u"Translations"_s).writeEntry("LANGUAGE", byCountry.contains(language) ? language : language.section(u'_', 0, 0));
    m_error = file()->sync() ? QString() : tr("The settings couldn't be saved to the disk.");
    load();
}

void Language::setSystem()
{
    m_error.clear();
    QStringList h{u"LANG="_s + withEncoding(m_language)};
    if (m_formats != m_language)
        for (const char *k : FormatKeys)
            h << QLatin1StringView(k) + u'=' + withEncoding(m_formats);
    Bus::call(this, Locale1, u"SetLocale"_s, {h, true}, [this](const QDBusMessage &o) {
        if (Bus::failed(o))
            m_error = tr("The language of the sign-in screen couldn't be changed.") + u' ' + Bus::proc(o);
        loadSystem();
    });
}
