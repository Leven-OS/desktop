// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "program-questions.h"
#include "file-picker.h"
#include <KApplicationTrader>
#include <KService>
#include <QDBusConnection>
#include <QUrl>

using namespace Qt::StringLiterals;

void ProgramQuestions::add(const QDBusObjectPath &request, const QVariantMap &data, const QDBusMessage &message, std::function<void(uint, const QString &)> po)
{
    message.setDelayedReply(true);
    auto *z = new PortalRequest(this);
    QDBusConnection::sessionBus().registerObject(request.path(), z, QDBusConnection::ExportScriptableSlots);
    connect(z, &PortalRequest::closeAction, this, [this, path = request.path()] {
        for (int i = 0; i < m_queue.size(); ++i)
            if (m_queue[i].path == path)
                return seal(i, 2);
    });
    m_queue << Question{request.path(), data, message, z, std::move(po)};
    if (m_queue.size() == 1)
        Q_EMIT changed();
}

void ProgramQuestions::seal(int i, uint how, const QString &chosenCount)
{
    const auto o = m_queue.takeAt(i);
    QDBusConnection::sessionBus().unregisterObject(o.path);
    if (o.request)
        o.request->deleteLater();
    // An empty value in the reply would crash the shell in libdbus
    if (o.po)
        o.po(how, chosenCount);
    else
        QDBusConnection::sessionBus().send(o.message.createReply(QVariantList{how, how == 0 && !chosenCount.isEmpty() ? QVariantMap{{u"choice"_s, chosenCount}} : QVariantMap()}));
    if (i == 0)
        Q_EMIT changed();
}

void ProgramQuestions::respond(bool yes, const QString &chosenCount)
{
    if (m_queue.isEmpty())
        return;
    const auto &d = m_queue.first().data;
    const bool isSelecting = d.contains(u"app"_s) || d.contains(u"image"_s);
    if (yes && isSelecting && chosenCount.isEmpty())
        return;
    seal(0, yes ? 0 : 1, isSelecting ? chosenCount : QString());
}

static QVariantMap description(const KService::Ptr &s)
{
    return {{u"id"_s, s->desktopEntryName()}, {u"label"_s, s->name()}, {u"icon"_s, s->icon()}};
}

void ProgramQuestions::supplementApps(QVariantMap &data, const QStringList &id, const QString &typ)
{
    QVariantList app, following;
    QStringList seen;
    const auto add = [&](QVariantList &destination, const KService::Ptr &s) {
        if (!s || s->noDisplay() || seen.contains(s->desktopEntryName()))
            return;
        seen << s->desktopEntryName();
        destination << description(s);
    };
    for (const auto &i : id)
        add(app, KService::serviceByDesktopName(i));
    if (!typ.isEmpty())
        for (const auto &s : KApplicationTrader::queryByMimeType(typ))
            add(app, s);
    for (const auto &s : KApplicationTrader::query([](const KService::Ptr &s) { return !s->exec().isEmpty(); }))
        add(following, s);
    std::sort(following.begin(), following.end(), [](const QVariant &a, const QVariant &b) { return QString::localeAwareCompare(a.toMap()[u"label"_s].toString(), b.toMap()[u"label"_s].toString()) < 0; });
    data[u"app"_s] = app;
    data[u"following"_s] = following;
}

void ProgramQuestions::changeApps(const QString &path, const QStringList &id)
{
    for (int i = 0; i < m_queue.size(); ++i)
        if (m_queue[i].path == path) {
            supplementApps(m_queue[i].data, id, m_queue[i].data[u"typ"_s].toString());
            if (i == 0)
                Q_EMIT changed();
        }
}

static QString programIcon(const QString &id)
{
    const auto s = KService::serviceByDesktopName(id);
    return s ? s->icon() : QString();
}

uint AccessPortal::AccessDialog(const QDBusObjectPath &request, const QString &app, const QString &, const QString &headline, const QString &subheading, const QString &text, const QVariantMap &options, const QDBusMessage &message, QVariantMap &)
{
    // GTK button labels carry a mnemonic underscore
    const auto without = [&](const QString &key) { return options.value(key).toString().remove(u'_'); };
    const QString icon = programIcon(app);
    m_questions.add(request, {{u"headline"_s, headline}, {u"text"_s, QStringList{subheading, text}.join(u'\n').trimmed()}, {u"icon"_s, icon.isEmpty() ? options.value(u"icon"_s).toString() : icon},
                             {u"yes"_s, without(u"grant_label"_s)}, {u"ne"_s, without(u"deny_label"_s)}}, message);
    return 0;
}

uint AppPortal::ChooseApplication(const QDBusObjectPath &request, const QString &, const QString &, const QStringList &menu, const QVariantMap &options, const QDBusMessage &message, QVariantMap &)
{
    QString name = options.value(u"filename"_s).toString();
    if (name.isEmpty())
        name = QUrl(options.value(u"uri"_s).toString()).toDisplayString(QUrl::RemoveUserInfo | QUrl::RemoveQuery);
    QVariantMap data{{u"file"_s, name}, {u"typ"_s, options.value(u"content_type"_s)}, {u"latest"_s, options.value(u"last_choice"_s)}};
    ProgramQuestions::supplementApps(data, menu, data[u"typ"_s].toString());
    m_questions.add(request, data, message);
    return 0;
}
