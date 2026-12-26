// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "image.h"
#include "program-questions.h"
#include <KService>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScreen>
#include <wayland-client.h>
#include <wayland-zkde-screencast-client-protocol.h>

using namespace Qt::StringLiterals;

// Portal reply shape: a(ua{sv})
struct PortalStream { uint node = 0; QVariantMap description; };
Q_DECLARE_METATYPE(PortalStream)
QDBusArgument &operator<<(QDBusArgument &a, const PortalStream &p)
{
    a.beginStructure();
    a << p.node << p.description;
    a.endStructure();
    return a;
}
const QDBusArgument &operator>>(const QDBusArgument &a, PortalStream &p)
{
    a.beginStructure();
    a >> p.node >> p.description;
    a.endStructure();
    return a;
}

namespace {
const zkde_screencast_stream_unstable_v1_listener listen = {
    [](void *destination, zkde_screencast_stream_unstable_v1 *) { Q_EMIT static_cast<Stream *>(destination)->finished(); },
    [](void *destination, zkde_screencast_stream_unstable_v1 *, uint32_t node) {
        static_cast<Stream *>(destination)->node = node;
        Q_EMIT static_cast<Stream *>(destination)->decided();
    },
    [](void *destination, zkde_screencast_stream_unstable_v1 *, const char *error) {
        qWarning() << "Screen sharing:" << error;
        static_cast<Stream *>(destination)->failed = true;
        Q_EMIT static_cast<Stream *>(destination)->decided();
    }};
const wl_registry_listener search = {
    [](void *destination, wl_registry *r, uint32_t id, const char *name, uint32_t version) {
        if (qstrcmp(name, zkde_screencast_unstable_v1_interface.name) == 0)
            *static_cast<zkde_screencast_unstable_v1 **>(destination) = static_cast<zkde_screencast_unstable_v1 *>(wl_registry_bind(r, id, &zkde_screencast_unstable_v1_interface, qMin(version, 1u)));
    },
    [](void *, wl_registry *, uint32_t) {}};
}

Stream::Stream(zkde_screencast_stream_unstable_v1 *stream, const QVariantMap &description, QObject *parent) : QObject(parent), description(description), m_stream(stream)
{
    zkde_screencast_stream_unstable_v1_add_listener(stream, &listen, this);
}

Stream::~Stream()
{
    // The KWin connection may be gone when the shell exits
    if (qGuiApp && qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>())
        zkde_screencast_stream_unstable_v1_close(m_stream);
}

Picture::~Picture()
{
    qDeleteAll(m_session);
}

bool Picture::attach()
{
    if (m_kwin)
        return true;
    auto *w = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!w)
        return false;
    auto *list = wl_display_get_registry(w->display());
    wl_registry_add_listener(list, &search, &m_kwin);
    wl_display_roundtrip(w->display());
    wl_registry_destroy(list);
    return m_kwin;
}

QStringList Picture::who() const
{
    QStringList v;
    for (const auto *r : m_session)
        if (!r->streams.isEmpty() && !v.contains(r->who))
            v << r->who;
    return v;
}

ScreenSession *Picture::session(const QString &path) const
{
    for (auto *r : m_session)
        if (r->path == path)
            return r;
    return nullptr;
}

bool Picture::establish(const QString &path)
{
    auto *r = new ScreenSession(path, this);
    if (!QDBusConnection::sessionBus().registerObject(path, r, QDBusConnection::ExportScriptableContents)) {
        delete r;
        return false;
    }
    m_session << r;
    connect(r, &ScreenSession::end, this, [this, r] { closeUp(r, false); });
    return true;
}

void Picture::closeUp(ScreenSession *r, bool report)
{
    if (!m_session.removeOne(r))
        return;
    // Not Q_EMIT: sent from another thread while the session is destroyed, could get lost
    if (report)
        QDBusConnection::sessionBus().send(QDBusMessage::createSignal(r->path, u"org.freedesktop.impl.portal.Session"_s, u"Closed"_s));
    qDeleteAll(std::exchange(r->streams, {}));
    QDBusConnection::sessionBus().unregisterObject(r->path);
    r->deleteLater();
    Q_EMIT changed();
}

void Picture::terminate()
{
    for (auto *r : QList(m_session))
        if (!r->streams.isEmpty())
            closeUp(r, true);
}

void Picture::begin(ScreenSession *r, const QDBusObjectPath &request, const QString &app, const QDBusMessage &message)
{
    const auto s = KService::serviceByDesktopName(app);
    r->who = s ? s->name() : tr("An app");
    const QVariantMap data{{u"image"_s, true}, {u"who"_s, r->who}, {u"screens"_s, bool(r->kinds & 1)}, {u"windows"_s, bool(r->kinds & 2)}, {u"more"_s, r->more}};
    m_questions.add(request, data, message, [this, path = r->path, message](uint how, const QString &chosenCount) {
        auto *r = session(path);
        if (how == 0 && r)
            return release(r, chosenCount, message);
        QDBusConnection::sessionBus().send(message.createReply(QVariantList{r ? how : 2u, QVariantMap()}));
    });
}

void Picture::release(ScreenSession *r, const QString &chosenCount, const QDBusMessage &message)
{
    if (attach())
        for (const auto &v : QJsonDocument::fromJson(chosenCount.toUtf8()).array()) {
            const QString window = v[u"window"].toString(), name = v[u"screen"].toString();
            if (!window.isEmpty()) {
                r->streams << new Stream(zkde_screencast_unstable_v1_stream_window(m_kwin, window.toUtf8().constData(), r->indicator), {{u"source_type"_s, 2u}}, r);
                continue;
            }
            for (auto *s : QGuiApplication::screens())
                if (auto *w = s->nativeInterface<QNativeInterface::QWaylandScreen>(); w && s->name() == name)
                    r->streams << new Stream(zkde_screencast_unstable_v1_stream_output(m_kwin, w->output(), r->indicator),
                                           {{u"source_type"_s, 1u}, {u"position"_s, s->geometry().topLeft()}, {u"size"_s, s->geometry().size()}}, r);
        }
    const auto decide = [this, r, message] {
        for (const auto *p : r->streams)
            if (!p->node && !p->failed)
                return;
        QList<PortalStream> doneImages;
        for (auto *p : QList(r->streams))
            if (p->failed) {
                r->streams.removeOne(p);
                p->deleteLater();
            } else {
                doneImages << PortalStream{p->node, p->description};
            }
        QVariantMap result;
        if (!doneImages.isEmpty())
            result[u"streams"_s] = QVariant::fromValue(doneImages);
        QDBusConnection::sessionBus().send(message.createReply(QVariantList{doneImages.isEmpty() ? 2u : 0u, result}));
        Q_EMIT changed();
    };
    for (auto *p : std::as_const(r->streams)) {
        connect(p, &Stream::decided, this, decide);
        connect(p, &Stream::finished, this, [this, r, p] {
            r->streams.removeOne(p);
            p->deleteLater();
            if (r->streams.isEmpty())
                closeUp(r, true);
        });
    }
    if (r->streams.isEmpty())
        decide();
}

ScreenPortal::ScreenPortal(QObject *portal, Picture &image) : QDBusAbstractAdaptor(portal), m_image(image)
{
    qDBusRegisterMetaType<PortalStream>();
    qDBusRegisterMetaType<QList<PortalStream>>();
}

uint ScreenPortal::CreateSession(const QDBusObjectPath &, const QDBusObjectPath &session, const QString &, const QVariantMap &, QVariantMap &)
{
    return m_image.establish(session.path()) ? 0 : 2;
}

uint ScreenPortal::SelectSources(const QDBusObjectPath &, const QDBusObjectPath &session, const QString &, const QVariantMap &options, QVariantMap &)
{
    auto *r = m_image.session(session.path());
    if (!r)
        return 2;
    r->kinds = options.value(u"types"_s, 1u).toUInt() & kinds();
    if (!r->kinds)
        r->kinds = 1;
    r->more = options.value(u"multiple"_s).toBool();
    r->indicator = options.value(u"cursor_mode"_s, 1u).toUInt();
    return 0;
}

uint ScreenPortal::Start(const QDBusObjectPath &request, const QDBusObjectPath &session, const QString &app, const QString &, const QVariantMap &, const QDBusMessage &message, QVariantMap &)
{
    auto *r = m_image.session(session.path());
    if (!r || !r->streams.isEmpty())
        return 2;
    m_image.begin(r, request, app, message);
    return 0;
}
