// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "portal.h"
#include "colors.h"
#include "load-fonts.h"
#include "settings.h"
#include "image.h"
#include "program-questions.h"
#include "file-picker.h"
#include <QColor>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <algorithm>

using namespace Qt::StringLiterals;

struct PortalColor {
    double r = 0, g = 0, b = 0;
    bool operator==(const PortalColor &) const = default;
};
Q_DECLARE_METATYPE(PortalColor)
static QDBusArgument &operator<<(QDBusArgument &a, const PortalColor &c)
{
    a.beginStructure();
    a << c.r << c.g << c.b;
    a.endStructure();
    return a;
}
static const QDBusArgument &operator>>(const QDBusArgument &a, PortalColor &c)
{
    a.beginStructure();
    a >> c.r >> c.g >> c.b;
    a.endStructure();
    return a;
}

Portal::Portal(const Settings &settings, ProgramQuestions &questions, Picture &image, QObject *parent) : QObject(parent), m_settings(settings)
{
    qDBusRegisterMetaType<PortalColor>();
    qDBusRegisterMetaType<SettingsGroups>();
    restore();
    new FilePicker(this);
    new AccessPortal(this, questions);
    new AppPortal(this, questions);
    new ScreenPortal(this, image);
    QDBusConnection::sessionBus().registerObject(u"/org/freedesktop/portal/desktop"_s, this,
        QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals | QDBusConnection::ExportAllProperties | QDBusConnection::ExportAdaptors);
}

void Portal::restore()
{
    const bool dark = m_settings.dark();
    const QColor tint = QColor::fromRgba(Colors::pack(m_settings.palette(), dark, m_settings.contrast()).fill);
    const SettingsGroups newer{
        {u"org.freedesktop.appearance"_s, {{u"color-scheme"_s, dark ? 1u : 2u},
                                           {u"accent-color"_s, QVariant::fromValue(PortalColor{tint.redF(), tint.greenF(), tint.blueF()})},
                                           {u"contrast"_s, m_settings.contrast() ? 1u : 0u},
                                           {u"reduced-motion"_s, m_settings.reduceMotion() ? 1u : 0u}}},
        {u"org.gnome.desktop.a11y.interface"_s, {{u"high-contrast"_s, m_settings.contrast()}}},
        {u"org.gnome.desktop.interface"_s, {{u"color-scheme"_s, dark ? u"prefer-dark"_s : u"prefer-light"_s},
                                            {u"gtk-theme"_s, QStringLiteral(PROJECT_ID)},
                                            {u"enable-animations"_s, !m_settings.reduceMotion()},
                                            {u"font-name"_s, QString(QString::fromUtf8(fontSet(m_settings.textFont())->text) + u" 10"_s)}}},
        {u"org.gnome.desktop.wm.preferences"_s, {{u"button-layout"_s, u":minimize,maximize,close"_s}}},
    };
    const SettingsGroups prior = std::exchange(m_values, newer);
    if (prior.isEmpty())
        return;
    for (auto s = newer.cbegin(); s != newer.cend(); ++s)
        for (auto k = s->cbegin(); k != s->cend(); ++k)
            if (prior.value(s.key()).value(k.key()) != k.value())
                Q_EMIT SettingChanged(s.key(), k.key(), QDBusVariant(k.value()));
}

QDBusVariant Portal::Read(const QString &group, const QString &key)
{
    const QVariant v = m_values.value(group).value(key);
    if (!v.isValid())
        sendErrorReply(u"org.freedesktop.portal.Error.NotFound"_s, u"Requested setting not found"_s);
    return QDBusVariant(v.isValid() ? v : QVariant(0));
}

SettingsGroups Portal::ReadAll(const QStringList &groups)
{
    // Empty list means everything, a trailing asterisk a whole branch
    const auto wants = [&](const QString &s) {
        return groups.isEmpty() || std::ranges::any_of(groups, [&](const QString &v) { return v.isEmpty() || v == s || (v.endsWith(u'*') && s.startsWith(QStringView(v).chopped(1))); });
    };
    SettingsGroups r;
    for (auto s = m_values.cbegin(); s != m_values.cend(); ++s)
        if (wants(s.key()))
            r.insert(s.key(), s.value());
    return r;
}
