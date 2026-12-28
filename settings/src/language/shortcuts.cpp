// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "shortcuts.h"
#include <KConfigGroup>
#include <KSharedConfig>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QKeySequence>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUuid>

using namespace Qt::StringLiterals;

struct MainEntry {
    QString component, action, friendlyComponent, label, defaultKey;
};

static QList<MainEntry> mainEntries()
{
    const QString shell = QStringLiteral(PROJECT_ID ".shell.desktop");
    return {
        {shell, u"menu"_s, u"Leven Desktop"_s, Shortcuts::tr("Open main menu"), u"Meta"_s},
        {u"kwin"_s, u"Overview"_s, u"KWin"_s, Shortcuts::tr("Overview of windows and desktops"), u"Meta+Tab"_s},
        {u"kwin"_s, u"Walk Through Windows"_s, u"KWin"_s, Shortcuts::tr("Switch window"), u"Alt+Tab"_s},
        {shell, u"files"_s, u"Leven Desktop"_s, Shortcuts::tr("Open Files"), u"Meta+E"_s},
        {shell, u"settings"_s, u"Leven Desktop"_s, Shortcuts::tr("Open Settings"), u"Meta+I"_s},
        {u"ksmserver"_s, u"Lock Session"_s, u"Session"_s, Shortcuts::tr("Lock screen"), u"Meta+L"_s},
        {shell, u"quick"_s, u"Leven Desktop"_s, Shortcuts::tr("Quick settings"), u"Meta+A"_s},
        {shell, u"sidebar"_s, u"Leven Desktop"_s, Shortcuts::tr("Calendar and notifications"), u"Meta+N"_s},
        {shell, u"stash"_s, u"Leven Desktop"_s, Shortcuts::tr("Clipboard history"), u"Meta+V"_s},
        {shell, u"chars"_s, u"Leven Desktop"_s, Shortcuts::tr("Emoji and characters"), u"Meta+."_s},
        {shell, u"wholeShot"_s, u"Leven Desktop"_s, Shortcuts::tr("Screenshot of the whole screen"), u"Print"_s},
        {shell, u"selectionShot"_s, u"Leven Desktop"_s, Shortcuts::tr("Screenshot of a selected area"), u"Shift+Print"_s},
        {shell, u"windowShot"_s, u"Leven Desktop"_s, Shortcuts::tr("Screenshot of the active window"), u"Alt+Print"_s},
        {shell, u"tasks"_s, u"Leven Desktop"_s, Shortcuts::tr("Task Manager"), u"Ctrl+Shift+Esc"_s},
        {shell, u"turnOff"_s, u"Leven Desktop"_s, Shortcuts::tr("Shut down menu"), u"Ctrl+Alt+Del"_s},
    };
}

static KSharedConfig::Ptr shortcutFile() { return KSharedConfig::openConfig(u"kglobalshortcutsrc"_s, KConfig::NoGlobals); }
static QString customDir() { return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/applications"_s; }

Shortcuts::Shortcuts(QObject *parent) : QObject(parent)
{
    load();
}

void Shortcuts::load()
{
    auto cfg = shortcutFile();
    cfg->reparseConfiguration();
    m_list.clear();
    for (const auto &e : mainEntries()) {
        const auto g = cfg->group(e.component);
        const QString raw = g.readEntry(e.action, QString());
        // Format in kglobalshortcutsrc: "current,default,friendly"
        const QString current = raw.isEmpty() ? e.defaultKey : raw.section(u',', 0, 0).section(u'\t', 0, 0);
        const QString shown = current == u"none"_s ? QString() : current;
        m_list << QVariantMap{
            {u"id"_s, e.component + u'/' + e.action},
            {u"component"_s, e.component},
            {u"action"_s, e.action},
            {u"friendlyComponent"_s, e.friendlyComponent},
            {u"label"_s, e.label},
            {u"key"_s, shown},
            {u"defaultKey"_s, e.defaultKey},
            {u"changed"_s, shown != e.defaultKey},
        };
    }

    m_customList.clear();
    const QDir dir(customDir());
    for (const QString &fn : dir.entryList({u"leven-custom-*.desktop"_s}, QDir::Files, QDir::Name)) {
        KConfig df(dir.filePath(fn), KConfig::SimpleConfig);
        const auto de = df.group(u"Desktop Entry"_s);
        const QString name = de.readEntry("Name", QString());
        const QString exec = de.readEntry("Exec", QString());
        const QString raw = cfg->group(fn).readEntry("_launch", QString());
        const QString key = raw.section(u',', 0, 0).section(u'\t', 0, 0);
        m_customList << QVariantMap{
            {u"id"_s, fn},
            {u"name"_s, name},
            {u"command"_s, exec},
            {u"key"_s, key == u"none"_s ? QString() : key},
        };
    }
    Q_EMIT changed();
}

int Shortcuts::changedCount() const
{
    int n = m_customList.size();
    for (const auto &v : m_list)
        if (v.toMap().value(u"changed"_s).toBool())
            n++;
    return n;
}

QString Shortcuts::conflict(const QString &keySequence, const QString &ignoreId) const
{
    const QString norm = QKeySequence::fromString(keySequence, QKeySequence::PortableText).toString(QKeySequence::PortableText);
    if (norm.isEmpty())
        return {};
    for (const auto &v : m_list) {
        const auto m = v.toMap();
        if (m[u"id"_s].toString() != ignoreId && QKeySequence::fromString(m[u"key"_s].toString(), QKeySequence::PortableText).toString(QKeySequence::PortableText) == norm)
            return m[u"label"_s].toString();
    }
    for (const auto &v : m_customList) {
        const auto m = v.toMap();
        if (m[u"id"_s].toString() != ignoreId && QKeySequence::fromString(m[u"key"_s].toString(), QKeySequence::PortableText).toString(QKeySequence::PortableText) == norm)
            return m[u"name"_s].toString();
    }
    return {};
}

bool Shortcuts::applyKGlobalAccel(const QString &component, const QString &action, const QString &friendlyComponent, const QString &friendlyAction, const QString &keySequence)
{
    const QKeySequence seq = QKeySequence::fromString(keySequence, QKeySequence::PortableText);
    const QString portable = seq.isEmpty() ? u"none"_s : seq.toString(QKeySequence::PortableText);

    // Notify KGlobalAccel over D-Bus (same interface kcm_keys uses)
    QList<int> keys;
    if (!seq.isEmpty())
        keys << seq[0].toCombined();
    auto msg = QDBusMessage::createMethodCall(u"org.kde.kglobalaccel"_s, u"/kglobalaccel"_s, u"org.kde.KGlobalAccel"_s, u"setForeignShortcutKeys"_s);
    msg.setArguments({QStringList{component, action, friendlyComponent, friendlyAction}, QVariant::fromValue(keys), uint(0x4)});
    QDBusConnection::sessionBus().call(msg, QDBus::NoBlock);

    auto cfg = shortcutFile();
    auto g = cfg->group(component);
    const QString existing = g.readEntry(action, QString());
    const QString def = existing.isEmpty() ? portable : existing.section(u',', 1, 1);
    g.writeEntry(action, u"%1,%2,%3"_s.arg(portable, def, friendlyAction));
    if (!cfg->sync()) {
        m_error = tr("The shortcut couldn't be saved. The disk may be full.");
        Q_EMIT changed();
        return false;
    }
    return true;
}

bool Shortcuts::setShortcut(const QString &component, const QString &action, const QString &friendlyComponent, const QString &friendlyAction, const QString &keySequence)
{
    m_error.clear();
    // Clear any conflicting main shortcut so two actions do not fight over the same key
    const QString norm = QKeySequence::fromString(keySequence, QKeySequence::PortableText).toString(QKeySequence::PortableText);
    if (!norm.isEmpty()) {
        for (const auto &v : m_list) {
            const auto m = v.toMap();
            if (m[u"id"_s].toString() != component + u'/' + action
                && QKeySequence::fromString(m[u"key"_s].toString(), QKeySequence::PortableText).toString(QKeySequence::PortableText) == norm) {
                applyKGlobalAccel(m[u"component"_s].toString(), m[u"action"_s].toString(), m[u"friendlyComponent"_s].toString(), m[u"label"_s].toString(), {});
            }
        }
    }
    const bool ok = applyKGlobalAccel(component, action, friendlyComponent, friendlyAction, keySequence);
    load();
    return ok;
}

void Shortcuts::resetShortcut(const QString &component, const QString &action, const QString &friendlyComponent, const QString &friendlyAction, const QString &defaultKey)
{
    setShortcut(component, action, friendlyComponent, friendlyAction, defaultKey);
}

void Shortcuts::resetAll()
{
    for (const auto &e : mainEntries())
        applyKGlobalAccel(e.component, e.action, e.friendlyComponent, e.label, e.defaultKey);
    load();
}

bool Shortcuts::addCustom(const QString &name, const QString &command, const QString &keySequence)
{
    m_error.clear();
    if (name.trimmed().isEmpty() || command.trimmed().isEmpty() || keySequence.trimmed().isEmpty())
        return false;
    QDir().mkpath(customDir());
    const QString id = u"leven-custom-%1.desktop"_s.arg(QUuid::createUuid().toString(QUuid::Id128).left(8));
    KConfig df(customDir() + u'/' + id, KConfig::SimpleConfig);
    auto de = df.group(u"Desktop Entry"_s);
    de.writeEntry("Type", "Application");
    de.writeEntry("NoDisplay", true);
    de.writeEntry("Name", name.trimmed());
    de.writeEntry("Exec", command.trimmed());
    de.writeEntry("X-KDE-GlobalAccel-CommandShortcut", true);
    if (!df.sync()) {
        m_error = tr("The custom shortcut couldn't be saved.");
        Q_EMIT changed();
        return false;
    }
    const bool ok = applyKGlobalAccel(id, u"_launch"_s, name.trimmed(), name.trimmed(), keySequence);
    load();
    return ok;
}

void Shortcuts::removeCustom(const QString &id)
{
    if (!id.startsWith("leven-custom-"_L1) || !id.endsWith(".desktop"_L1))
        return;
    QFile::remove(customDir() + u'/' + id);
    auto cfg = shortcutFile();
    cfg->deleteGroup(id);
    cfg->sync();
    load();
}
