// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "shortcuts.h"
#include <KConfig>
#include <KConfigGroup>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QKeySequence>
#include <QStandardPaths>
#include <QUuid>

using namespace Qt::StringLiterals;

QDBusArgument &operator<<(QDBusArgument &to, const Chord &chord)
{
    to.beginStructure();
    to << chord.keys;
    to.endStructure();
    return to;
}

const QDBusArgument &operator>>(const QDBusArgument &from, Chord &chord)
{
    from.beginStructure();
    from >> chord.keys;
    from.endStructure();
    return from;
}

static QDBusMessage ask(const QString &method, const QVariantList &arguments)
{
    auto message = QDBusMessage::createMethodCall(u"org.kde.kglobalaccel"_s, u"/kglobalaccel"_s, u"org.kde.KGlobalAccel"_s, method);
    message.setArguments(arguments);
    return QDBusConnection::sessionBus().call(message, QDBus::Block, 3000);
}

static QList<Chord> keysOf(const QString &method, const QStringList &action)
{
    const QDBusReply<QList<Chord>> reply = ask(method, {action});
    QList<Chord> keys = reply.value();
    keys.removeIf([](const Chord &c) { return c.keys.value(0) == 0; });
    return keys;
}

static QString shown(const QList<Chord> &keys)
{
    return keys.isEmpty() ? QString() : QKeySequence(keys.first().keys.value(0)).toString(QKeySequence::PortableText);
}

static QStringList owner(int key) { return QDBusReply<QStringList>(ask(u"action"_s, {key})).value(); }

struct Known {
    QString component, action, label;
    // Set where the system registers the combination without a default
    int fixed = 0;
};

static QList<Known> known()
{
    const QString shell = QStringLiteral(PROJECT_ID);
    return {
        {shell, u"menu"_s, Shortcuts::tr("Open main menu")},
        {u"kwin"_s, u"Prostredi Prehled"_s, Shortcuts::tr("Overview of windows and desktops"), (Qt::META | Qt::Key_Tab).toCombined()},
        {u"kwin"_s, u"Walk Through Windows"_s, Shortcuts::tr("Switch window")},
        {shell, u"files"_s, Shortcuts::tr("Open Files")},
        {shell, u"settings"_s, Shortcuts::tr("Open Settings")},
        {u"ksmserver"_s, u"Lock Session"_s, Shortcuts::tr("Lock screen")},
        {shell, u"quick"_s, Shortcuts::tr("Quick settings")},
        {shell, u"sidebar"_s, Shortcuts::tr("Calendar and notifications")},
        {shell, u"stash"_s, Shortcuts::tr("Clipboard history")},
        {shell, u"chars"_s, Shortcuts::tr("Emoji and characters")},
        {shell, u"tiling"_s, Shortcuts::tr("Window layout")},
        {shell, u"wholeShot"_s, Shortcuts::tr("Screenshot of the whole screen")},
        {shell, u"selectionShot"_s, Shortcuts::tr("Screenshot of a selected area")},
        {shell, u"windowShot"_s, Shortcuts::tr("Screenshot of the active window")},
        {shell, u"tasks"_s, Shortcuts::tr("Task Manager")},
        {shell, u"turnOff"_s, Shortcuts::tr("Shut down menu")},
    };
}

static QString customFolder() { return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/applications"_s; }
static bool isCustom(const QString &component) { return component.startsWith("leven-custom-"_L1) && component.endsWith(".desktop"_L1); }

// id is "component/action", the other two parts of an action id are only names
static QStringList actionOf(const QString &id)
{
    const QString component = id.section(u'/', 0, 0), action = id.section(u'/', 1);
    return {component, action, component, action};
}

// The combinations an action returns to, without those the system gives to another one
static QList<Chord> usualOf(const QString &id)
{
    QList<Chord> usual = keysOf(u"defaultShortcutKeys"_s, actionOf(id));
    for (const Known &k : known())
        if (k.fixed && k.component + u'/' + k.action != id)
            usual.removeIf([&k](const Chord &c) { return c.keys.value(0) == k.fixed; });
        else if (k.fixed && usual.isEmpty())
            usual = {{{k.fixed, 0, 0, 0}}};
    return usual;
}

Shortcuts::Shortcuts(QObject *parent) : QObject(parent)
{
    qDBusRegisterMetaType<Chord>();
    qDBusRegisterMetaType<QList<Chord>>();
    reload();
}

void Shortcuts::reload()
{
    m_list.clear();
    for (const Known &k : known()) {
        const QString id = k.component + u'/' + k.action;
        const QList<Chord> usual = usualOf(id), now = keysOf(u"shortcutKeys"_s, actionOf(id));
        // Nothing is listed for a part of the system that is not running
        if (usual.isEmpty() && now.isEmpty())
            continue;
        const bool kept = now.isEmpty() ? usual.isEmpty()
            : std::any_of(usual.begin(), usual.end(), [&now](const Chord &c) { return c.keys.value(0) == now.first().keys.value(0); });
        m_list << QVariantMap{{u"id"_s, id}, {u"label"_s, k.label}, {u"key"_s, shown(now)}, {u"changed"_s, !kept}};
    }
    m_custom.clear();
    const QDir folder(customFolder());
    for (const QString &file : folder.entryList({u"leven-custom-*.desktop"_s}, QDir::Files, QDir::Name)) {
        const KConfig entry(folder.filePath(file), KConfig::SimpleConfig);
        const auto group = entry.group(u"Desktop Entry"_s);
        const QString id = file + u"/_launch"_s;
        m_custom << QVariantMap{{u"id"_s, id}, {u"name"_s, group.readEntry("Name", QString())}, {u"command"_s, group.readEntry("Exec", QString())},
                                {u"key"_s, shown(keysOf(u"shortcutKeys"_s, actionOf(id)))}};
    }
    Q_EMIT changed();
}

int Shortcuts::changedCount() const
{
    int count = m_custom.size();
    for (const auto &entry : m_list)
        count += entry.toMap().value(u"changed"_s).toBool();
    return count;
}

QString Shortcuts::understood(const QString &typed) const
{
    const QString text = typed.trimmed();
    if (text.compare(u"Meta"_s, Qt::CaseInsensitive) == 0)
        return u"Meta"_s;
    const QKeySequence sequence = QKeySequence::fromString(text, QKeySequence::PortableText);
    if (sequence.count() != 1 || sequence[0].key() == Qt::Key_unknown)
        return {};
    // A plain or shifted character would take that key away from typing
    const bool types = sequence[0].key() < Qt::Key_Escape && !(sequence[0].keyboardModifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
    return types ? QString() : sequence.toString(QKeySequence::PortableText);
}

static int keyOf(const QString &canonical)
{
    return canonical == u"Meta"_s ? int(Qt::Key_Meta) : QKeySequence::fromString(canonical, QKeySequence::PortableText)[0].toCombined();
}

QString Shortcuts::conflict(const QString &typed, const QString &id) const
{
    const QString canonical = understood(typed);
    if (canonical.isEmpty())
        return {};
    const QStringList other = owner(keyOf(canonical));
    if (other.size() < 4 || other.value(0) + u'/' + other.value(1) == id)
        return {};
    for (const auto &list : {m_list, m_custom})
        for (const auto &entry : list) {
            const auto map = entry.toMap();
            if (map.value(u"id"_s).toString() == other.value(0) + u'/' + other.value(1))
                return map.value(map.contains(u"label"_s) ? u"label"_s : u"name"_s).toString();
        }
    return other.value(3);
}

bool Shortcuts::assign(const QStringList &action, const QList<Chord> &keys)
{
    const QDBusMessage reply = ask(u"setForeignShortcutKeys"_s, {action, QVariant::fromValue(keys)});
    if (reply.type() != QDBusMessage::ErrorMessage)
        return true;
    m_error = tr("The shortcut couldn't be saved.") + u' ' + reply.errorMessage();
    return false;
}

// Takes the combination away from whoever has it, so two actions never share one
bool Shortcuts::release(int key, const QStringList &keeper)
{
    const QStringList other = owner(key);
    if (other.size() < 4 || (other.value(0) == keeper.value(0) && other.value(1) == keeper.value(1)))
        return true;
    QList<Chord> keys = keysOf(u"shortcutKeys"_s, other);
    keys.removeIf([key](const Chord &c) { return c.keys.value(0) == key; });
    return assign(other, keys);
}

void Shortcuts::setShortcut(const QString &id, const QString &typed)
{
    m_error.clear();
    const QString canonical = understood(typed);
    if (!typed.trimmed().isEmpty() && canonical.isEmpty())
        return;
    const QStringList action = actionOf(id);
    // Further combinations of the same action stay, only the shown one changes
    QList<Chord> keys = keysOf(u"shortcutKeys"_s, action);
    if (!keys.isEmpty())
        keys.removeFirst();
    if (!canonical.isEmpty()) {
        const int key = keyOf(canonical);
        if (!release(key, action))
            return reload();
        keys.removeIf([key](const Chord &c) { return c.keys.value(0) == key; });
        keys.prepend({{key, 0, 0, 0}});
    }
    assign(action, keys);
    reload();
}

void Shortcuts::resetShortcut(const QString &id)
{
    m_error.clear();
    const QStringList action = actionOf(id);
    const QList<Chord> usual = usualOf(id);
    for (const Chord &c : usual)
        release(c.keys.value(0), action);
    assign(action, usual);
    reload();
}

void Shortcuts::resetAll()
{
    // Each reset reloads both lists, so walk copies
    const QVariantList list = m_list, custom = m_custom;
    for (const auto &entry : list)
        if (const auto map = entry.toMap(); map.value(u"changed"_s).toBool())
            resetShortcut(map.value(u"id"_s).toString());
    for (const auto &entry : custom)
        removeCustom(entry.toMap().value(u"id"_s).toString());
}

void Shortcuts::addCustom(const QString &name, const QString &command, const QString &typed)
{
    m_error.clear();
    const QString canonical = understood(typed);
    if (name.trimmed().isEmpty() || command.trimmed().isEmpty() || canonical.isEmpty())
        return;
    QDir().mkpath(customFolder());
    const QString component = u"leven-custom-%1.desktop"_s.arg(QUuid::createUuid().toString(QUuid::Id128).left(8));
    KConfig entry(customFolder() + u'/' + component, KConfig::SimpleConfig);
    auto group = entry.group(u"Desktop Entry"_s);
    group.writeEntry("Type", "Application");
    group.writeEntry("NoDisplay", true);
    group.writeEntry("Name", name.trimmed());
    group.writeEntry("Exec", command.trimmed());
    group.writeEntry("X-KDE-GlobalAccel-CommandShortcut", true);
    if (!entry.sync()) {
        m_error = tr("The shortcut couldn't be saved.");
        return reload();
    }
    const QStringList action{component, u"_launch"_s, name.trimmed(), name.trimmed()};
    ask(u"doRegister"_s, {action});
    // The service only takes keys for a new action as its owner: present, not loaded from the file
    if (release(keyOf(canonical), action)) {
        const QList<Chord> keys{{{keyOf(canonical), 0, 0, 0}}};
        const QDBusMessage reply = ask(u"setShortcutKeys"_s, {action, QVariant::fromValue(keys), uint(2 | 4)});
        if (reply.type() == QDBusMessage::ErrorMessage)
            m_error = tr("The shortcut couldn't be saved.") + u' ' + reply.errorMessage();
    }
    reload();
}

void Shortcuts::removeCustom(const QString &id)
{
    const QString component = id.section(u'/', 0, 0);
    if (!isCustom(component))
        return;
    ask(u"unregister"_s, {component, u"_launch"_s});
    QFile::remove(customFolder() + u'/' + component);
    reload();
}
