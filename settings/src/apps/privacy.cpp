// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "privacy.h"
#include "bus.h"
#include <KConfigGroup>
#include <KRecentDocument>
#include <KService>
#include <KSharedConfig>
#include <QTimer>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QDBusConnectionInterface>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <algorithm>
#include <memory>
#include <signal.h>

using namespace Qt::StringLiterals;

using App = QMap<QString, QStringList>;

// Tables and values from xdg-desktop-portal: shared/xdp-types.h, desktop-portal/location.c
struct Kind { QString name, table, id; QStringList yes, ne; };
static const QList<Kind> &kinds()
{
    static const QList<Kind> d{{u"camera"_s, u"devices"_s, u"camera"_s, {u"yes"_s}, {u"no"_s}},
        {u"place"_s, u"location"_s, u"location"_s, {u"EXACT"_s, u"0"_s}, {u"NONE"_s, u"0"_s}},
        {u"shot"_s, u"screenshot"_s, u"screenshot"_s, {u"yes"_s}, {u"no"_s}},
        {u"background_mode"_s, u"background"_s, u"background"_s, {u"yes"_s}, {u"no"_s}}};
    return d;
}
static const Bus::Goal PermissionStore{u"org.freedesktop.impl.portal.PermissionStore"_s, u"/org/freedesktop/impl/portal/PermissionStore"_s, u"org.freedesktop.impl.portal.PermissionStore"_s};

static KConfigGroup recent() { return KSharedConfig::openConfig()->group(u"RecentDocuments"_s); }

Privacy::Privacy(QObject *parent) : QObject(parent)
{
    qDBusRegisterMetaType<App>();
    connect(&m_camera, &Camera::changed, this, &Privacy::changed);
    QDBusConnection::sessionBus().connect(PermissionStore.service, PermissionStore.path, PermissionStore.iface, u"Changed"_s, this, SLOT(load()));
    load();
}

void Privacy::load()
{
    auto remaining = std::make_shared<qsizetype>(kinds().size());
    auto newer = std::make_shared<QVariantMap>();
    for (const auto &d : kinds())
        Bus::call(this, PermissionStore, u"Lookup"_s, {d.table, d.id}, [this, remaining, newer, d](const QDBusMessage &o) {
            QVariantList v;
            // An error means nobody has asked yet
            const auto who = Bus::failed(o) ? App() : qdbus_cast<App>(o.arguments().value(0));
            for (auto it = who.cbegin(); it != who.cend(); ++it) {
                const QString first = it.value().value(0);
                // "ask" or empty: the user has not decided yet
                if (first.isEmpty() || first == u"ask"_s)
                    continue;
                const auto s = it.key().isEmpty() ? KService::Ptr() : KService::serviceByDesktopName(it.key());
                v << QVariantMap{{u"id"_s, it.key()}, {u"label"_s, s ? s->name() : it.key().isEmpty() ? tr("Programs that come with the system") : it.key()}, {u"icon"_s, s ? s->icon() : u"application-x-executable"_s}, {u"allowed"_s, first != d.ne.constFirst()}};
            }
            std::sort(v.begin(), v.end(), [](const QVariant &a, const QVariant &b) { return a.toMap()[u"label"_s].toString().localeAwareCompare(b.toMap()[u"label"_s].toString()) < 0; });
            newer->insert(d.name, v);
            if (--*remaining)
                return;
            m_grant = *newer;
            m_loaded = true;
            Q_EMIT changed();
        }, QDBusConnection::sessionBus());
}

void Privacy::answer(const QDBusMessage &o)
{
    if (Bus::failed(o)) {
        m_error = tr("The change wasn't saved. Try it again.");
        Q_EMIT changed();
    }
    load();
}

void Privacy::apply(const QString &kind, const QString &app, bool yes)
{
    for (const auto &d : kinds())
        if (d.name == kind)
            Bus::call(this, PermissionStore, u"SetPermission"_s, {d.table, true, d.id, app, yes ? d.yes : d.ne}, [this](const QDBusMessage &o) { answer(o); }, QDBusConnection::sessionBus());
}

void Privacy::forget(const QString &kind, const QString &app)
{
    for (const auto &d : kinds())
        if (d.name == kind)
            Bus::call(this, PermissionStore, u"DeletePermission"_s, {d.table, d.id, app}, [this](const QDBusMessage &o) { answer(o); }, QDBusConnection::sessionBus());
}

void Privacy::compute()
{
    m_fileCount = KRecentDocument::recentUrls().size();
    Q_EMIT changed();
}

bool Privacy::remembering() const { return recent().readEntry("UseRecent", true); }

void Privacy::setRemembering(bool yes)
{
    auto g = recent();
    g.writeEntry("UseRecent", yes, KConfig::Global | KConfig::Notify);
    g.sync();
    // When disabled, the KDE library would delete it itself on the next opened file
    if (!yes)
        return clearHistory();
    Q_EMIT changed();
}

bool Privacy::readsDocuments() const
{
    if (m_readingRunning)
        return m_readingLater.value_or(*m_readingRunning);
    return KConfig(u"baloofilerc"_s).group(u"Basic Settings"_s).readEntry("Indexing-Enabled", false);
}

static void eraseRead()
{
    for (const auto &s : {u"index"_s, u"index-lock"_s})
        QFile::remove(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/baloo/"_s + s);
}

void Privacy::setReading(bool yes)
{
    // One at a time: a late disable would delete the index a new enable already created
    if (m_readingRunning) {
        m_readingLater = yes;
        Q_EMIT changed();
        return;
    }
    m_readingRunning = yes;
    auto *p = new QProcess(this);
    const auto end = [this, yes](bool ok) {
        if (ok && !yes)
            eraseRead();
        if (!ok)
            m_error = tr("The change wasn't saved. Try it again.");
        m_readingRunning.reset();
        Q_EMIT changed();
        if (const auto further = std::exchange(m_readingLater, std::nullopt); further && *further != yes)
            setReading(*further);
    };
    // A stopping service lingers up to 15 s and blocks a new one, so kill it
    const auto ranOut = [this, end] {
        const QString name = u"org.kde.baloo"_s;
        auto *watcher = new QDBusServiceWatcher(name, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForUnregistration, this);
        auto *longest = new QTimer(watcher);
        const auto done = [this, watcher, longest, end] {
            longest->stop();
            watcher->disconnect(this);
            watcher->deleteLater();
            end(true);
        };
        connect(watcher, &QDBusServiceWatcher::serviceUnregistered, this, done);
        connect(longest, &QTimer::timeout, this, done);
        longest->start(5'000);
        const QDBusReply<uint> number = QDBusConnection::sessionBus().interface()->servicePid(name);
        if (!number.isValid())
            done();
        else if (number.value() > 1)
            kill(pid_t(number.value()), SIGKILL);
    };
    connect(p, &QProcess::finished, this, [p, yes, end, ranOut](int code) {
        p->deleteLater();
        if (code != 0 || yes)
            return end(code == 0);
        eraseRead();
        ranOut();
    });
    connect(p, &QProcess::errorOccurred, this, [p, end](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        p->deleteLater();
        end(false);
    });
    p->start(u"balooctl6"_s, {yes ? u"enable"_s : u"disable"_s});
}

void Privacy::clearHistory()
{
    KRecentDocument::clear();
    m_fileCount = KRecentDocument::recentUrls().size();
    Q_EMIT changed();
}
