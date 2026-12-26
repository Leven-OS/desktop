// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "colors.h"
#include "load-fonts.h"
#include "settings.h"
#include <QObject>
#include <QTranslator>
#include <QVariantMap>
#include <memory>

// Nobody installs our translator inside KWin, so read the file directly
inline QString translated(const char *context, const char *text)
{
    static QTranslator t;
    static const bool ok = t.load(QLocale(), QStringLiteral("decoration"), QStringLiteral("_"), QStringLiteral(":/translations"));
    const QString s = ok ? t.translate(context, text) : QString();
    return s.isEmpty() ? QString::fromLatin1(text) : s;
}

// Colors for the Alt+Tab switcher and window overview running inside KWin
class ColorSwitcher : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QColor area READ area NOTIFY change)
    Q_PROPERTY(QColor chosenCount READ chosenCount NOTIFY change)
    Q_PROPERTY(QColor hover READ hover NOTIFY change)
    Q_PROPERTY(QColor text READ text NOTIFY change)
    Q_PROPERTY(QString textFont READ textFont NOTIFY change)
    Q_PROPERTY(QVariantMap texts READ texts CONSTANT)
    Q_PROPERTY(int corner READ corner NOTIFY change)
public:
    ColorSwitcher(std::shared_ptr<Settings> n, QObject *owner) : QObject(owner), m_n(std::move(n)) { connect(m_n.get(), &Settings::changed, this, &ColorSwitcher::change); }
    QColor area() const { return QColor::fromRgb(pack().overlay); }
    QColor chosenCount() const { return QColor::fromRgba(pack().chosenCount); }
    QColor hover() const { return QColor::fromRgba(pack().hover); }
    QColor text() const { return QColor::fromRgba(pack().text); }
    QString textFont() const { const QString r = QString::fromLatin1(fontSet(m_n->textFont())->text); loadFont(r); return r; }
    QVariantMap texts() const
    {
        return {{QStringLiteral("addButton"), translated("ColorSwitcher", "Add desktop")}, {QStringLiteral("closeAction"), translated("ColorSwitcher", "Close window")}, {QStringLiteral("removeButton"), translated("ColorSwitcher", "Remove desktop")}, {QStringLiteral("blankMessage"), translated("ColorSwitcher", "No open windows")}};
    }
    int corner() const { return int(m_n->corners()); }
Q_SIGNALS:
    void change();
private:
    Colors::Pack pack() const { return Colors::pack(m_n->palette(), m_n->dark(), m_n->contrast()); }
    std::shared_ptr<Settings> m_n;
};
