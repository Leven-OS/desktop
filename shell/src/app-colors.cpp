// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app-colors.h"
#include "icons.h"
#include "colors.h"
#include "load-fonts.h"
#include "settings.h"
#include <KConfig>
#include <KConfigGroup>
#include <KSharedConfig>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QSaveFile>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

static QColor blend(QRgb a, QRgb b, double ratio)
{
    return QColor(qRound(qRed(a) + (qRed(b) - qRed(a)) * ratio), qRound(qGreen(a) + (qGreen(b) - qGreen(a)) * ratio), qRound(qBlue(a) + (qBlue(b) - qBlue(a)) * ratio));
}

// Write kdeglobals at once, then notify: KDE rereads only files newer than its last read
using Messaging = QList<QDBusMessage>;

static QDBusMessage kdeChange(int kind)
{
    auto m = QDBusMessage::createSignal(u"/KGlobalSettings"_s, u"org.kde.KGlobalSettings"_s, u"notifyChange"_s);
    m.setArguments({kind, 0});
    return m;
}

// KDE and GTK apps read the font from here, GTK via the KDE bridge service
static void passFont(const Settings &n, const KSharedConfigPtr &k, Messaging &messaging)
{
    const auto *pack = fontSet(n.textFont());
    const auto write = [](const char *household, qreal extent, int fontWeight) {
        QFont f(QString::fromLatin1(household));
        f.setPointSizeF(extent);
        f.setWeight(QFont::Weight(fontWeight));
        return f.toString();
    };
    KConfigGroup g = k->group(u"General"_s);
    const QString text = write(pack->text, 10, 400);
    if (g.readEntry("font") == text)
        return;
    for (const char *key : {"font", "menuFont", "toolBarFont"})
        g.writeEntry(key, text, KConfig::Notify);
    g.writeEntry("smallestReadableFont", write(pack->text, 9, 400));
    k->group(u"WM"_s).writeEntry("activeFont", write(pack->accentFamily, 10, 500));
    messaging << kdeChange(1);
}

static void passIcons(const Settings &n, const KSharedConfigPtr &k, Messaging &messaging)
{
    KConfigGroup g = k->group(u"Icons"_s);
    const QString name = IconSets::name(n);
    if (g.readEntry("Theme") == name)
        return;
    g.writeEntry("Theme", name, KConfig::Notify);
    // Running programs: KDE icon library and Qt have separate messages, 4 = icons changed
    for (int group = 0; group < 6; ++group) {
        auto m = QDBusMessage::createSignal(u"/KIconLoader"_s, u"org.kde.KIconLoader"_s, u"iconChanged"_s);
        m.setArguments({group});
        messaging << m;
    }
    messaging << kdeChange(4);
}

// Colors and shapes for one GTK version (4 GNOME, 3 LibreOffice, Firefox); needs restart
static void passGtkCss(const Settings &n, bool dark, const QString &path, const QString &templateText)
{
    const QByteArray marker = "/* " PROJECT_ID ": written by the desktop, changes get overwritten */\n";
    QByteArray ted;
    if (QFile f(path); f.open(QIODevice::ReadOnly))
        ted = f.readAll();
    if (!ted.isEmpty() && !ted.startsWith(marker))
        return;
    QFile pattern(templateText);
    if (!pattern.open(QIODevice::ReadOnly))
        return qWarning("The program is missing the GTK theme");
    QByteArray css = marker + pattern.readAll();
    const auto &b = Colors::pack(n.palette(), dark, n.contrast());
    css.replace("%base%", dark ? "gtk-contained-dark.css" : "gtk-contained.css");
    const auto tint = [&css](const char *name, QRgb c) {
        css.replace(QByteArray("%") + name + "%", QStringLiteral("rgba(%1,%2,%3,%4)").arg(qRed(c)).arg(qGreen(c)).arg(qBlue(c)).arg(qAlpha(c) / 255.0, 0, 'f', 3).toLatin1());
    };
    tint("backdrop", b.backdrop); tint("sidebar", b.sidebar); tint("raised", b.raised); tint("text", b.text); tint("text2", b.text2);
    tint("card", b.card); tint("button", b.button); tint("hover", b.hover); tint("keystroke", b.keystroke); tint("is_active", b.is_active);
    tint("fill", b.fill); tint("fillText", b.fillText); tint("accent", b.accent); tint("line", b.line); tint("margin", b.margin);
    tint("lowered", b.lowered); tint("activeField", b.activeField); tint("closeAction", b.closeAction); tint("error", b.error); tint("warning", b.warning); tint("success", b.success);
    css.replace("%corner%", QByteArray::number(n.corners()));
    css.replace("%textFont%", fontSet(n.textFont())->text);
    css.replace("%headline%", fontSet(n.textFont())->accentFamily);
    if (css == ted)
        return;
    QDir().mkpath(QFileInfo(path).path());
    if (QSaveFile f(path); !f.open(QIODevice::WriteOnly) || f.write(css) < 0 || !f.commit())
        qWarning("Could not save the GTK theme");
}

static void passGtk(const Settings &n)
{
    const QString settings = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    for (const QString &version : {u"3.0"_s, u"4.0"_s}) {
        QDir().mkpath(settings + u"/gtk-"_s + version);
        KConfig k(settings + u"/gtk-"_s + version + u"/settings.ini"_s, KConfig::SimpleConfig);
        KConfigGroup g(&k, u"Settings"_s);
        g.writeEntry("gtk-theme-name", PROJECT_ID);
        g.writeEntry("gtk-decoration-layout", ":minimize,maximize,close");
        g.writeEntry("gtk-application-prefer-dark-theme", n.dark());
        g.writeEntry("gtk-font-name", QString(QString::fromUtf8(fontSet(n.textFont())->text) + u" 10"_s));
    }
    passGtkCss(n, n.dark(), settings + u"/gtk-4.0/gtk.css"_s, u":/Shell/gtk/gtk.css"_s);
    // GTK 3 gets a whole theme with light and dark, also visible to Flathub LibreOffice
    const QString theme = QDir::homePath() + u"/.themes/" PROJECT_ID "/gtk-3.0/"_s;
    passGtkCss(n, false, theme + u"gtk.css"_s, u":/Shell/gtk/gtk3.css"_s);
    passGtkCss(n, true, theme + u"gtk-dark.css"_s, u":/Shell/gtk/gtk3.css"_s);
}

// Terminal (Konsole): our profile and colors, user profiles stay
static void passTerminal(const Settings &n)
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/konsole/"_s;
    const auto &b = Colors::pack(n.palette(), n.dark(), n.contrast());
    const auto &z = Colors::Terminal[n.dark()];
    const QRgb black = n.dark() ? blend(b.backdrop, b.text, 0.18).rgb() : b.text, white = n.dark() ? blend(b.backdrop, b.text, 0.85).rgb() : blend(b.backdrop, b.text, 0.25).rgb();
    const QRgb colors[8] = {black, z[0], z[1], z[2], z[3], z[4], z[5], white};
    QString s = u"[General]\nDescription=%1\nOpacity=1\n"_s.arg(QCoreApplication::translate("AppColors", "Matches the system"));
    const auto writeOut = [&s](const QString &name, const QColor &c) { s += u"\n[%1]\nColor=%2,%3,%4\n"_s.arg(name).arg(c.red()).arg(c.green()).arg(c.blue()); };
    for (const char *k : {"", "Faint", "Intense"}) {
        writeOut(u"Background"_s + QLatin1StringView(k), QColor::fromRgb(b.backdrop));
        writeOut(u"Foreground"_s + QLatin1StringView(k), QLatin1StringView(k) == "Faint"_L1 ? QColor::fromRgb(b.text2) : QColor::fromRgb(b.text));
    }
    for (int i = 0; i < 8; ++i) {
        const QString j = u"Color"_s + QString::number(i);
        writeOut(j, QColor::fromRgb(colors[i]));
        writeOut(j + u"Faint"_s, blend(colors[i], b.backdrop, 0.25));
        writeOut(j + u"Intense"_s, blend(colors[i], b.text, 0.25));
    }
    QFont textFont(u"Noto Sans Mono"_s, 11);
    textFont.setStyleHint(QFont::Monospace);
    const QString profile = u"[Appearance]\nColorScheme=" PROJECT_ID "\nFont=%3\nLineSpacing=2\n\n[Cursor Options]\nCursorShape=1\n\n[General]\nName=%1\nParent=FALLBACK/\nTerminalColumns=100\nTerminalRows=28\nTerminalMargin=12\n\n[Interaction Options]\nUnderlineFilesEnabled=true\n\n[Scrolling]\nHistorySize=10000\n\n[Terminal Features]\nBlinkingCursorEnabled=%2\n"_s
        .arg(QCoreApplication::translate("AppColors", "Matches the system"), n.reduceMotion() ? u"false"_s : u"true"_s, textFont.toString());
    QDir().mkpath(folder);
    for (const auto &[name, contents] : {std::pair{u"" PROJECT_ID ".colorscheme"_s, s}, std::pair{u"" PROJECT_ID ".profile"_s, profile}}) {
        if (QFile f(folder + name); f.open(QIODevice::ReadOnly) && f.readAll() == contents.toUtf8())
            continue;
        if (QSaveFile f(folder + name); !f.open(QIODevice::WriteOnly) || f.write(contents.toUtf8()) < 0 || !f.commit())
            qWarning("Could not save the terminal appearance");
    }
}

static void passColors(const Settings &n, const KSharedConfigPtr &k, Messaging &messaging)
{
    const auto &b = Colors::pack(n.palette(), n.dark(), n.contrast());
    const QString name = QStringLiteral(PROJECT_ID) + u"-"_s + n.palette() + (n.dark() ? u"-dark"_s : u"-light"_s);
    KConfigGroup general = k->group(u"General"_s);
    if (general.readEntry("ColorScheme") == name)
        return;
    const auto group = [&](const QString &label, QRgb backdrop, QRgb text, QRgb text2, QRgb accent) {
        KConfigGroup g = k->group(u"Colors:"_s + label);
        const auto writeOut = [&](const char *key, const QColor &c) { g.writeEntry(key, QColor(c.red(), c.green(), c.blue())); };
        writeOut("BackgroundNormal", QColor::fromRgb(backdrop));
        writeOut("BackgroundAlternate", blend(backdrop, text, 0.04));
        writeOut("ForegroundNormal", QColor::fromRgb(text));
        writeOut("ForegroundInactive", QColor::fromRgb(text2));
        writeOut("ForegroundActive", QColor::fromRgb(accent));
        writeOut("ForegroundLink", QColor::fromRgb(accent));
        writeOut("ForegroundVisited", QColor::fromRgb(text2));
        writeOut("ForegroundNegative", QColor::fromRgb(b.error));
        writeOut("ForegroundNeutral", QColor::fromRgb(b.warning));
        writeOut("ForegroundPositive", QColor::fromRgb(b.success));
        writeOut("DecorationFocus", QColor::fromRgb(b.accent));
        writeOut("DecorationHover", QColor::fromRgb(b.accent));
    };
    group(u"View"_s, b.backdrop, b.text, b.text2, b.accent);
    for (const auto &s : {u"Window"_s, u"Header"_s, u"Complementary"_s})
        group(s, b.sidebar, b.text, b.text2, b.accent);
    for (const auto &s : {u"Button"_s, u"Tooltip"_s})
        group(s, b.raised, b.text, b.text2, b.accent);
    group(u"Selection"_s, b.fill, b.fillText, b.fillText, b.fillText);
    KConfigGroup wm = k->group(u"WM"_s);
    wm.writeEntry("activeBackground", QColor::fromRgb(b.sidebar));
    wm.writeEntry("activeForeground", QColor::fromRgb(b.text));
    wm.writeEntry("inactiveBackground", QColor::fromRgb(b.sidebar));
    wm.writeEntry("inactiveForeground", QColor::fromRgb(b.text2));
    general.writeEntry("ColorScheme", name, KConfig::Notify);
    messaging << kdeChange(0);
}

void AppColors::handOver(const Settings &n)
{
    passTerminal(n);
    passGtk(n);
    auto k = KSharedConfig::openConfig(u"kdeglobals"_s, KConfig::SimpleConfig);
    Messaging messaging;
    passFont(n, k, messaging);
    passIcons(n, k, messaging);
    passColors(n, k, messaging);
    if (messaging.isEmpty())
        return;
    k->sync();
    for (const auto &z : std::as_const(messaging))
        QDBusConnection::sessionBus().send(z);
}
