// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "windows.h"
#include "colors.h"
#include <KConfigGroup>
#include <KSharedConfig>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

using namespace Qt::StringLiterals;

static QDBusPendingCall kwin(const QString &method_name, const QVariantList &params = {})
{
    auto m = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Scripting"_s, u"org.kde.kwin.Scripting"_s, method_name);
    m.setArguments(params);
    return QDBusConnection::sessionBus().asyncCall(m);
}

Windows::Windows(const QString &id, QObject *parent)
    : QObject(parent), m_id(id), m_name(id + u".spaces"_s)
{
    auto *watcher = new QDBusServiceWatcher(u"org.kde.KWin"_s, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForRegistration, this);
    connect(watcher, &QDBusServiceWatcher::serviceRegistered, this, &Windows::upload);
}

void Windows::setSpace(int space)
{
    if (space == m_space)
        return;
    m_space = space;
    upload();
}

void Windows::setBar(const QString &description)
{
    if (description == m_toolRow)
        return;
    m_toolRow = description;
    upload();
}

static QByteArray contents(const QString &name)
{
    QFile f(u":/Shell/kwin/"_s + name);
    if (!f.open(QIODevice::ReadOnly))
        qFatal("The program is missing script %s", qUtf8Printable(name));
    return f.readAll();
}

void Windows::upload()
{
    // Wait for both, or the script loads twice at startup
    if (m_space < 0 || m_toolRow.isEmpty())
        return;
    const QByteArray script = (contents(u"shared.js"_s) + contents(u"spaces.js"_s) + contents(u"dragging.js"_s) + contents(u"assist.js"_s) + contents(u"island.js"_s))
        .replace("%SPACE%", QByteArray::number(m_space)).replace("%TOOL_ROW%", m_toolRow.toUtf8()).replace("%SHELL%", m_id.toUtf8() + ".Shell");
    const QString path = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + u"/"_s + m_name + u".js"_s;
    // After a shell crash the old script stays in KWin; its name is on the file's first line
    QString lastOne = name();
    if (QFile old(path); m_order == 0 && old.open(QIODevice::ReadOnly))
        lastOne = QString::fromUtf8(old.readLine()).mid(2).trimmed();
    ++m_order;
    QSaveFile goal(path);
    if (!goal.open(QIODevice::WriteOnly)
        || goal.write("//" + name().toUtf8() + "\n") < 0 || goal.write(script) < 0 || !goal.commit()) {
        qWarning("Could not prepare the window gaps script");
        return;
    }
    // New name each time, KWin unloads late and would reject the same name
    kwin(u"unloadScript"_s, {lastOne});
    auto *waiting = new QDBusPendingCallWatcher(kwin(u"loadScript"_s, {goal.fileName(), name()}), this);
    connect(waiting, &QDBusPendingCallWatcher::finished, this, [waiting] {
        const QDBusPendingReply<int> answer = *waiting;
        if (answer.isError() || answer.value() < 0)
            qWarning("KWin did not accept the window gaps script: %s", qUtf8Printable(answer.error().message()));
        else
            kwin(u"start"_s);
        waiting->deleteLater();
    });
}

void Windows::setBlur(int strength)
{
    if (strength < 1 || strength == m_blurring)
        return;
    m_blurring = strength;
    auto config = KSharedConfig::openConfig(u"kwinrc"_s);
    KConfigGroup group = config->group(u"Effect-blur"_s);
    if (group.readEntry("BlurStrength", 0) == strength && group.readEntry("Saturation", 0.0) == Colors::Saturation)
        return;
    group.writeEntry("BlurStrength", strength);
    group.writeEntry("Saturation", Colors::Saturation);
    config->sync();
    auto m = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Effects"_s, u"org.kde.kwin.Effects"_s, u"reconfigureEffect"_s);
    m.setArguments({u"blur"_s});
    QDBusConnection::sessionBus().asyncCall(m);
}

static void refreshKwin() { QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/KWin"_s, u"org.kde.KWin"_s, u"reconfigure"_s)); }

void Windows::setSnapping(bool yes)
{
    KConfigGroup group = KSharedConfig::openConfig(u"kwinrc"_s)->group(u"Windows"_s);
    if (group.readEntry("ElectricBorderTiling", true) == yes && group.readEntry("ElectricBorderMaximize", true) == yes)
        return;
    group.writeEntry("ElectricBorderTiling", yes);
    group.writeEntry("ElectricBorderMaximize", yes);
    group.sync();
    refreshKwin();
}

void Windows::setNight(bool yes, int temperature)
{
    KConfigGroup group = KSharedConfig::openConfig(u"kwinrc"_s)->group(u"NightColor"_s);
    if (group.readEntry("Active", false) == yes && group.readEntry("NightTemperature", 4000) == temperature)
        return;
    // A manual switch applies immediately and permanently, not only at night
    group.writeEntry("Mode", "Constant");
    group.writeEntry("NightTemperature", qBound(1700, temperature, 6500));
    group.writeEntry("Active", yes, KConfig::Notify);
    group.sync();
    refreshKwin();
}

void Windows::proved(const QJsonObject &todo)
{
    // Own file and name per task, so two quick ones do not collide
    const QString name = m_id + u".todo"_s + QString::number(QCoreApplication::applicationPid()) + u'-' + QString::number(++m_todo);
    const QString path = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + u"/"_s + name + u".js"_s;
    QFile goal(path);
    if (!goal.open(QIODevice::WriteOnly)) {
        qWarning("Could not prepare the KWin job");
        return;
    }
    goal.write((contents(u"shared.js"_s) + contents(u"tiling.js"_s)).replace("%TODO%", QJsonDocument(todo).toJson(QJsonDocument::Compact)).replace("%SHELL%", m_id.toUtf8() + ".Shell"));
    goal.close();
    auto *waiting = new QDBusPendingCallWatcher(kwin(u"loadScript"_s, {path, name}), this);
    connect(waiting, &QDBusPendingCallWatcher::finished, this, [this, waiting, path, name] {
        const QDBusPendingReply<int> answer = *waiting;
        if (answer.isError() || answer.value() < 0)
            qWarning("KWin did not accept the job: %s", qUtf8Printable(answer.error().message()));
        else
            kwin(u"start"_s);
        waiting->deleteLater();
        QTimer::singleShot(2000, this, [path, name] { kwin(u"unloadScript"_s, {name}); QFile::remove(path); });
    });
}

void Windows::detectActive() { proved({{u"co"_s, u"reveal"_s}}); }
void Windows::place(const QString &window, int tiling, int cast) { proved({{u"co"_s, u"place"_s}, {u"window"_s, window}, {u"tiling"_s, tiling}, {u"cast"_s, cast}, {u"space"_s, m_space}}); }
void Windows::fill(const QString &window, const QString &zone) { proved({{u"co"_s, u"fill"_s}, {u"window"_s, window}, {u"zone"_s, QJsonDocument::fromJson(zone.toUtf8()).object()}, {u"space"_s, m_space}}); }
void Windows::release(const QString &window) { proved({{u"co"_s, u"vacant"_s}, {u"window"_s, window}}); }
void Windows::hideWindow(const QString &window) { proved({{u"co"_s, u"hideWindow"_s}, {u"window"_s, window}}); }

void Windows::goToDesktop(const QString &id)
{
    auto m = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/VirtualDesktopManager"_s, u"org.freedesktop.DBus.Properties"_s, u"Set"_s);
    m.setArguments({u"org.kde.KWin.VirtualDesktopManager"_s, u"current"_s, QVariant::fromValue(QDBusVariant(id))});
    QDBusConnection::sessionBus().asyncCall(m);
}

void Windows::allowToFront() { proved({{u"co"_s, u"ahead"_s}}); }

void Windows::setDecoration()
{
    auto config = KSharedConfig::openConfig(u"kwinrc"_s);
    KConfigGroup group = config->group(u"org.kde.kdecoration2"_s);
    const QString decoration = m_id + u".decoration"_s;
    KConfigGroup switcher = config->group(u"TabBox"_s);
    if (group.readEntry("library") == decoration && switcher.readEntry("LayoutName") == m_id + u".switcher"_s && !switcher.readEntry("HighlightWindows", true))
        return;
    // Window highlighting would hide the wallpaper too, leaving black behind the switcher
    switcher.writeEntry("HighlightWindows", false);
    switcher.writeEntry("LayoutName", m_id + u".switcher"_s);
    group.writeEntry("library", decoration);
    group.writeEntry("theme", QString());
    config->sync();
    refreshKwin();
}

static QDBusPendingCall effects(const QString &method_name, const QString &name)
{
    auto m = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Effects"_s, u"org.kde.kwin.Effects"_s, method_name);
    m.setArguments({name});
    return QDBusConnection::sessionBus().asyncCall(m);
}

void Windows::setMotion(bool limit)
{
    // Reduced motion applies to all programs, not only our controls
    KConfigGroup sharedReason = KSharedConfig::openConfig(u"kdeglobals"_s)->group(u"KDE"_s);
    if (limit != (sharedReason.readEntry("AnimationDurationFactor", 1.0) == 0)) {
        sharedReason.writeEntry("AnimationDurationFactor", limit ? 0.0 : 1.0, KConfig::Notify);
        sharedReason.sync();
    }
    if (m_motion)
        return;
    m_motion = true;
    // Desktop icons and widgets are shared, so only windows slide between desktops
    KConfigGroup slide = KSharedConfig::openConfig(u"kwinrc"_s)->group(u"Effect-slide"_s);
    if (!slide.hasKey("SlideBackground")) {
        slide.writeEntry("SlideBackground", false);
        slide.sync();
        effects(u"reconfigureEffect"_s, u"slide"_s);
    }
    turnOnEffect(u".motion"_s, {u"maximize"_s, u"scale"_s});
    turnOnEffect(u".overview"_s, {u"overview"_s});
}

void Windows::turnOnEffect(const QString &name, const QStringList &spots)
{
    const QString nas = m_id + name;
    auto *waiting = new QDBusPendingCallWatcher(effects(u"loadEffect"_s, nas), this);
    connect(waiting, &QDBusPendingCallWatcher::finished, this, [waiting, nas, spots] {
        const QDBusPendingReply<bool> answer = *waiting;
        waiting->deleteLater();
        KConfigGroup group = KSharedConfig::openConfig(u"kwinrc"_s)->group(u"Plugins"_s);
        // From the second login KWin loads it itself and rejects it again
        if ((answer.isError() || !answer.value()) && !group.readEntry(nas + u"Enabled"_s, false)) {
            qWarning("KWin did not accept effect %s: %s", qUtf8Printable(nas), qUtf8Printable(answer.error().message()));
            return;
        }
        for (const QString &spot : spots) {
            effects(u"unloadEffect"_s, spot);
            group.writeEntry(spot + u"Enabled"_s, false);
        }
        group.writeEntry(nas + u"Enabled"_s, true);
        group.sync();
    });
}

void Windows::cleanup() { kwin(u"unloadScript"_s, {name()}).waitForFinished(); }
