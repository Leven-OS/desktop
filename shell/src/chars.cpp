// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "chars.h"
#include "searching.h"
#include <QClipboard>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QSaveFile>
#include <QStandardPaths>
#include <QtEndian>
#include <wayland-client.h>
#include <wayland-fake-input-client-protocol.h>

using namespace Qt::StringLiterals;

namespace {
// Characters hard to find on a Czech keyboard; emoji come from the dictionary
struct { const char *character, *label; } const Special[] = {
    {"„", QT_TRANSLATE_NOOP("Chars", "opening quote")}, {"“", QT_TRANSLATE_NOOP("Chars", "closing quote")}, {"‚", QT_TRANSLATE_NOOP("Chars", "single opening quote")}, {"‘", QT_TRANSLATE_NOOP("Chars", "single closing quote")},
    {"’", QT_TRANSLATE_NOOP("Chars", "apostrophe")}, {"»", QT_TRANSLATE_NOOP("Chars", "right guillemet")}, {"«", QT_TRANSLATE_NOOP("Chars", "left guillemet")}, {"–", QT_TRANSLATE_NOOP("Chars", "dash")}, {"—", QT_TRANSLATE_NOOP("Chars", "long dash")},
    {"…", QT_TRANSLATE_NOOP("Chars", "ellipsis")}, {"•", QT_TRANSLATE_NOOP("Chars", "bullet")}, {"·", QT_TRANSLATE_NOOP("Chars", "middle dot")}, {"§", QT_TRANSLATE_NOOP("Chars", "section sign")}, {"¶", QT_TRANSLATE_NOOP("Chars", "paragraph sign")},
    {"†", QT_TRANSLATE_NOOP("Chars", "dagger")}, {"№", QT_TRANSLATE_NOOP("Chars", "number sign")}, {"©", QT_TRANSLATE_NOOP("Chars", "copyright")}, {"®", QT_TRANSLATE_NOOP("Chars", "registered")}, {"™", QT_TRANSLATE_NOOP("Chars", "trademark")},
    {"€", QT_TRANSLATE_NOOP("Chars", "euro")}, {"£", QT_TRANSLATE_NOOP("Chars", "pound")}, {"¥", QT_TRANSLATE_NOOP("Chars", "yen")}, {"¢", QT_TRANSLATE_NOOP("Chars", "cent")}, {"₿", QT_TRANSLATE_NOOP("Chars", "bitcoin")},
    {"°", QT_TRANSLATE_NOOP("Chars", "degree")}, {"‰", QT_TRANSLATE_NOOP("Chars", "per mille")}, {"±", QT_TRANSLATE_NOOP("Chars", "plus minus")}, {"×", QT_TRANSLATE_NOOP("Chars", "times")}, {"÷", QT_TRANSLATE_NOOP("Chars", "divided by")},
    {"≈", QT_TRANSLATE_NOOP("Chars", "approximately")}, {"≠", QT_TRANSLATE_NOOP("Chars", "not equal")}, {"≤", QT_TRANSLATE_NOOP("Chars", "less or equal")}, {"≥", QT_TRANSLATE_NOOP("Chars", "greater or equal")}, {"∞", QT_TRANSLATE_NOOP("Chars", "infinity")},
    {"√", QT_TRANSLATE_NOOP("Chars", "square root")}, {"∑", QT_TRANSLATE_NOOP("Chars", "sum")}, {"∫", QT_TRANSLATE_NOOP("Chars", "integral")}, {"∅", QT_TRANSLATE_NOOP("Chars", "empty set, diameter")}, {"²", QT_TRANSLATE_NOOP("Chars", "squared")}, {"³", QT_TRANSLATE_NOOP("Chars", "cubed")},
    {"½", QT_TRANSLATE_NOOP("Chars", "one half")}, {"¼", QT_TRANSLATE_NOOP("Chars", "one quarter")}, {"¾", QT_TRANSLATE_NOOP("Chars", "three quarters")}, {"←", QT_TRANSLATE_NOOP("Chars", "arrow left")}, {"→", QT_TRANSLATE_NOOP("Chars", "arrow right")},
    {"↑", QT_TRANSLATE_NOOP("Chars", "arrow up")}, {"↓", QT_TRANSLATE_NOOP("Chars", "arrow down")}, {"↔", QT_TRANSLATE_NOOP("Chars", "arrow both ways")}, {"⇒", QT_TRANSLATE_NOOP("Chars", "double arrow right")}, {"✓", QT_TRANSLATE_NOOP("Chars", "check mark")},
    {"✗", QT_TRANSLATE_NOOP("Chars", "cross mark")}, {"★", QT_TRANSLATE_NOOP("Chars", "star")}, {"☆", QT_TRANSLATE_NOOP("Chars", "empty star")}, {"♥", QT_TRANSLATE_NOOP("Chars", "heart")}, {"♪", QT_TRANSLATE_NOOP("Chars", "note")},
    {"α", QT_TRANSLATE_NOOP("Chars", "alpha")}, {"β", QT_TRANSLATE_NOOP("Chars", "beta")}, {"γ", QT_TRANSLATE_NOOP("Chars", "gamma")}, {"δ", QT_TRANSLATE_NOOP("Chars", "delta")}, {"λ", QT_TRANSLATE_NOOP("Chars", "lambda")}, {"μ", QT_TRANSLATE_NOOP("Chars", "mu, micro")},
    {"π", QT_TRANSLATE_NOOP("Chars", "pi")}, {"σ", QT_TRANSLATE_NOOP("Chars", "sigma")}, {"φ", QT_TRANSLATE_NOOP("Chars", "phi")}, {"Ω", QT_TRANSLATE_NOOP("Chars", "omega, ohm")}, {"ß", QT_TRANSLATE_NOOP("Chars", "sharp s")}, {"ä", QT_TRANSLATE_NOOP("Chars", "a umlaut")},
    {"ö", QT_TRANSLATE_NOOP("Chars", "o umlaut")}, {"ü", QT_TRANSLATE_NOOP("Chars", "u umlaut")}, {"ñ", QT_TRANSLATE_NOOP("Chars", "n with tilde")}, {"ç", QT_TRANSLATE_NOOP("Chars", "c with cedilla")}, {"ł", QT_TRANSLATE_NOOP("Chars", "l with stroke")},
};
constexpr int CharacterGroup = 8;

int groupFromDictionary(quint32 k)
{
    switch (k) {
    case 1: case 2: return 1;
    case 4: return 2;
    case 5: return 3;
    case 6: return 4;
    case 7: return 5;
    case 8: return 6;
    }
    return 7;
}

// Foreign file, every length is checked
struct ImageReader {
    const QByteArray d;
    qsizetype p = 0;
    bool ok = true;
    quint32 number()
    {
        if (!ok || d.size() - p < 4)
            return ok = false, 0;
        const auto v = qFromLittleEndian<quint32>(d.constData() + p);
        p += 4;
        return v;
    }
    QString text()
    {
        const quint32 n = number();
        if (!ok || n > quint64(d.size() - p))
            return ok = false, QString();
        const QString v = QString::fromUtf8(d.constData() + p, n);
        p += n;
        return v;
    }
};

const wl_registry_listener listener = {
    [](void *destination, wl_registry *r, uint32_t id, const char *name, uint32_t version) {
        if (qstrcmp(name, org_kde_kwin_fake_input_interface.name) == 0)
            *static_cast<std::pair<org_kde_kwin_fake_input *, uint> *>(destination) = {static_cast<org_kde_kwin_fake_input *>(wl_registry_bind(r, id, &org_kde_kwin_fake_input_interface, qMin(version, 6u))), version};
    },
    [](void *, wl_registry *, uint32_t) {}};
}

Chars::Chars(const QString &file, QObject *parent)
    : QAbstractListModel(parent), m_file(file)
{
    QFile f(file);
    if (f.open(QIODevice::ReadOnly))
        m_lastTime = QJsonDocument::fromJson(f.readAll()).toVariant().toStringList().mid(0, LastTime);
    m_release.setSingleShot(true);
    m_release.setInterval(60'000);
    connect(&m_release, &QTimer::timeout, this, [this] {
        beginResetModel();
        m_everything = {};
        m_shown = {};
        endResetModel();
        Q_EMIT changed();
    });
}

Chars::~Chars()
{
    if (m_input)
        org_kde_kwin_fake_input_destroy(m_input);
    if (m_registry)
        wl_registry_destroy(m_registry);
}

QVariant Chars::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= m_shown.size())
        return {};
    const Vec &v = m_everything[m_shown[index.row()]];
    return role == Label ? QVariant(v.label) : role == Character ? QVariant(v.character) : role == IsColorful ? QVariant(v.group != CharacterGroup) : QVariant();
}

void Chars::load()
{
    if (!m_everything.isEmpty())
        return;
    // Czech, or English when there is no dictionary for the language
    QStringList languages;
    for (const QString &j : QLocale().uiLanguages(QLocale::TagSeparator::Underscore))
        languages << j << j.section(u'_', 0, 0);
    for (const QString &j : languages << u"en"_s) {
        QFile f(QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"plasma/emoji/"_s + j + u".dict"_s));
        if (f.fileName().isEmpty() || !f.open(QIODevice::ReadOnly))
            continue;
        ImageReader c{qUncompress(f.readAll())};
        const quint32 how_many = c.number();
        for (quint32 i = 0; i < how_many && c.ok; ++i) {
            Vec v{c.text(), c.text(), {}, groupFromDictionary(c.number())};
            for (quint32 k = c.number(); k > 0 && c.ok; --k)
                v.words << c.text();
            // Skip skin tones, keep neutral
            const auto body = v.character.toUcs4();
            if (c.ok && std::none_of(body.cbegin(), body.cend(), [](uint b) { return b >= 0x1F3FB && b <= 0x1F3FF; }))
                m_everything << v;
        }
        break;
    }
    for (const auto &z : Special)
        m_everything << Vec{QString::fromUtf8(z.character), tr(z.label), {}, CharacterGroup};
}

void Chars::align()
{
    beginResetModel();
    m_shown.clear();
    const QString query = m_searchField.trimmed();
    if (!query.isEmpty()) {
        QList<std::pair<int, int>> found_match;
        for (int i = 0; i < m_everything.size(); ++i)
            if (const int s = m_everything[i].character == query ? 0 : Searching::matching(query, m_everything[i].label, m_everything[i].words); s >= 0)
                found_match << std::pair{s, i};
        std::stable_sort(found_match.begin(), found_match.end(), [](auto a, auto b) { return a.first < b.first; });
        for (const auto &n : found_match.mid(0, 180))
            m_shown << n.second;
    } else if (m_group == 0) {
        for (const QString &z : std::as_const(m_lastTime))
            if (const auto i = std::find_if(m_everything.cbegin(), m_everything.cend(), [&z](const Vec &v) { return v.character == z; }); i != m_everything.cend())
                m_shown << int(i - m_everything.cbegin());
    } else {
        for (int i = 0; i < m_everything.size(); ++i)
            if (m_everything[i].group == m_group)
                m_shown << i;
    }
    endResetModel();
    Q_EMIT changed();
}

void Chars::setSearching(const QString &text)
{
    if (text == m_searchField)
        return;
    m_searchField = text;
    align();
}

void Chars::setGroup(int group)
{
    if (group == m_group)
        return;
    m_group = group;
    align();
}

void Chars::open_up()
{
    m_release.stop();
    m_waiting.clear();
    load();
    m_searchField.clear();
    m_group = m_lastTime.isEmpty() ? 1 : 0;
    align();
}

void Chars::closeUp() { m_release.start(); }

void Chars::selection(int line)
{
    if (line < 0 || line >= m_shown.size())
        return;
    m_waiting = m_everything[m_shown[line]].character;
    m_lastTime.removeAll(m_waiting);
    m_lastTime.prepend(m_waiting);
    m_lastTime = m_lastTime.mid(0, LastTime);
    QSaveFile f(m_file);
    if (f.open(QIODevice::WriteOnly) && f.write(QJsonDocument(QJsonArray::fromStringList(m_lastTime)).toJson()) > 0)
        f.commit();
}

void Chars::send()
{
    if (m_waiting.isEmpty())
        return;
    // Meanwhile KWin returns the keyboard to the window being typed in
    QTimer::singleShot(120, this, [this] { textLabel(std::exchange(m_waiting, {})); });
}

bool Chars::attach()
{
    if (m_input)
        return true;
    auto *w = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!w)
        return false;
    if (!m_registry) {
        std::pair<org_kde_kwin_fake_input *, uint> found_match{};
        m_registry = wl_display_get_registry(w->display());
        wl_registry_add_listener(m_registry, &listener, &found_match);
        wl_display_roundtrip(w->display());
        std::tie(m_input, m_version) = found_match;
        // The listener points to a local variable, it must stop listening
        wl_registry_destroy(std::exchange(m_registry, nullptr));
        if (m_input)
            org_kde_kwin_fake_input_authenticate(m_input, PROJECT_ID, "emoji");
    }
    return m_input;
}

void Chars::textLabel(const QString &text)
{
    if (text.isEmpty())
        return;
    if (!attach() || m_version < ORG_KDE_KWIN_FAKE_INPUT_KEYBOARD_KEYSYM_SINCE_VERSION) {
        // Older KWin cannot type the character, at least it can be pasted
        qGuiApp->clipboard()->setText(text);
        return;
    }
    for (const uint pt : text.toUcs4()) {
        const uint character = pt < 0x100 ? pt : 0x01000000 | pt;
        org_kde_kwin_fake_input_keyboard_keysym(m_input, character, WL_KEYBOARD_KEY_STATE_PRESSED);
        org_kde_kwin_fake_input_keyboard_keysym(m_input, character, WL_KEYBOARD_KEY_STATE_RELEASED);
    }
}
