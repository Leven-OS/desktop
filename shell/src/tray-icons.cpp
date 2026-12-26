// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "tray-icons.h"
#include <KWaylandExtras>
#include <QDBusArgument>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDir>
#include <QFuture>
#include <QPixmap>
#include <QRegularExpression>
#include <QtEndian>

using namespace Qt::StringLiterals;

static const QString WATCHER = u"org.kde.StatusNotifierWatcher"_s;
static const QString ENTRY = u"org.kde.StatusNotifierItem"_s;
static const QString MENU = u"com.canonical.dbusmenu"_s;
static QDBusConnection bus() { return QDBusConnection::sessionBus(); }

Watcher::Watcher(QObject *parent) : QObject(parent)
{
    m_isLive.setConnection(bus());
    m_isLive.setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(&m_isLive, &QDBusServiceWatcher::serviceUnregistered, this, [this](const QString &s) {
        m_isLive.removeWatchedService(s);
        const auto duplicate = m_entries;
        for (const QString &p : duplicate)
            if (p.section(u'/', 0, 0) == s) {
                m_entries.removeAll(p);
                Q_EMIT StatusNotifierItemUnregistered(p);
            }
    });
    if (bus().registerService(WATCHER))
        bus().registerObject(u"/StatusNotifierWatcher"_s, this, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals | QDBusConnection::ExportAllProperties);
}

void Watcher::RegisterStatusNotifierItem(const QString &service)
{
    // Some send a service name, others only a path and the sender is the service
    const QString who = service.startsWith(u'/') ? message().service() : service.section(u'/', 0, 0);
    const QString path = service.contains(u'/') ? service.mid(service.indexOf(u'/')) : u"/StatusNotifierItem"_s;
    const QString p = who + path;
    if (who.isEmpty() || m_entries.contains(p) || m_entries.size() >= 64)
        return;
    m_entries << p;
    m_isLive.addWatchedService(who);
    Q_EMIT StatusNotifierItemRegistered(p);
}

TrayIcons::TrayIcons(QObject *parent) : QAbstractListModel(parent)
{
    bus().connect(WATCHER, u"/StatusNotifierWatcher"_s, WATCHER, u"StatusNotifierItemRegistered"_s, this, SLOT(add(QString)));
    bus().connect(WATCHER, u"/StatusNotifierWatcher"_s, WATCHER, u"StatusNotifierItemUnregistered"_s, this, SLOT(remove(QString)));
    m_reread.setSingleShot(true);
    m_reread.setInterval(100);
    connect(&m_reread, &QTimer::timeout, this, [this] { for (const QString &a : std::exchange(m_pending, {})) load(a); });

    auto h = QDBusMessage::createMethodCall(WATCHER, u"/StatusNotifierWatcher"_s, WATCHER, u"RegisterStatusNotifierHost"_s);
    h << bus().baseService();
    bus().asyncCall(h);
    auto m = QDBusMessage::createMethodCall(WATCHER, u"/StatusNotifierWatcher"_s, u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
    m << WATCHER << u"RegisteredStatusNotifierItems"_s;
    auto *c = new QDBusPendingCallWatcher(bus().asyncCall(m), this);
    connect(c, &QDBusPendingCallWatcher::finished, this, [this, c] {
        const QDBusPendingReply<QDBusVariant> o = *c;
        c->deleteLater();
        if (o.isError())
            return;
        for (const QString &a : o.value().variant().toStringList())
            add(a);
    });
}

QVariant TrayIcons::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const Program &p = m_programs[m_shown[index.row()]];
    return role == Label ? QVariant(p.label) : role == Icon ? QVariant::fromValue(p.icon) : role == OnlyMenu ? QVariant(p.onlyMenu) : role == Description ? QVariant(p.description) : role == Mask ? QVariant(p.mask) : QVariant();
}

void TrayIcons::add(const QString &address)
{
    if (address.indexOf(u'/') < 1 || std::any_of(m_programs.cbegin(), m_programs.cend(), [&](const Program &p) { return p.address == address; }))
        return;
    Program p;
    p.address = address;
    p.service = address.section(u'/', 0, 0);
    p.path = address.mid(address.indexOf(u'/'));
    m_programs << p;
    for (const auto *s : {"NewIcon", "NewTitle", "NewStatus", "NewAttentionIcon", "NewToolTip", "NewMenu"})
        bus().connect(p.service, p.path, ENTRY, QString::fromLatin1(s), this, SLOT(change()));
    load(address);
}

void TrayIcons::remove(const QString &address)
{
    m_programs.removeIf([&](const Program &p) { return p.address == address; });
    align();
}

void TrayIcons::change()
{
    // The caller cannot be identified reliably, reread all
    for (const Program &p : std::as_const(m_programs))
        m_pending.insert(p.address);
    m_reread.start();
}

QIcon TrayIcons::fromPicture(const QVariant &pole)
{
    if (pole.userType() != qMetaTypeId<QDBusArgument>())
        return {};
    const auto a = pole.value<QDBusArgument>();
    if (a.currentType() != QDBusArgument::ArrayType)
        return {};
    QIcon icon;
    a.beginArray();
    while (!a.atEnd()) {
        int s = 0, v = 0;
        QByteArray d;
        a.beginStructure();
        a >> s >> v >> d;
        a.endStructure();
        if (s < 1 || v < 1 || s > 1024 || v > 1024 || d.size() < qsizetype(s) * v * 4)
            continue;
        QImage o(s, v, QImage::Format_ARGB32);
        const auto *z = reinterpret_cast<const uchar *>(d.constData());
        for (int y = 0; y < v; ++y) {
            auto *r = reinterpret_cast<QRgb *>(o.scanLine(y));
            for (int x = 0; x < s; ++x, z += 4)
                r[x] = qFromBigEndian<quint32>(z);
        }
        icon.addPixmap(QPixmap::fromImage(o));
    }
    a.endArray();
    return icon;
}

void TrayIcons::load(const QString &address)
{
    const auto i = std::find_if(m_programs.cbegin(), m_programs.cend(), [&](const Program &p) { return p.address == address; });
    if (i == m_programs.cend())
        return;
    auto m = QDBusMessage::createMethodCall(i->service, i->path, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
    m << ENTRY;
    auto *c = new QDBusPendingCallWatcher(bus().asyncCall(m, 5000), this);
    connect(c, &QDBusPendingCallWatcher::finished, this, [this, c, address] {
        const QDBusPendingReply<QVariantMap> o = *c;
        c->deleteLater();
        const auto p = std::find_if(m_programs.begin(), m_programs.end(), [&](const Program &x) { return x.address == address; });
        if (o.isError() || p == m_programs.end())
            return;
        const QVariantMap v = o.value();
        const QString status = v.value(u"Status"_s).toString();
        const bool warning = status == "NeedsAttention"_L1;
        p->passive = status == "Passive"_L1;
        p->onlyMenu = v.value(u"ItemIsMenu"_s).toBool();
        p->menu = v.value(u"Menu"_s).value<QDBusObjectPath>().path();
        p->label = v.value(u"Title"_s).toString();
        // Discord has its name only in the tooltip, Id is „discord_status_icon_1“
        QString headline;
        p->description = hintLabel(v.value(u"ToolTip"_s), &headline);
        // „TelegramDesktop“ and „Telegram Desktop“ are the same, prefer the latter
        if (p->label.isEmpty() || QString(headline).remove(u' ').compare(QString(p->label).remove(u' '), Qt::CaseInsensitive) == 0)
            p->label = headline;
        if (p->label.isEmpty())
            p->label = v.value(u"Id"_s).toString();
        if (p->description.isEmpty() && headline != p->label)
            p->description = headline;
        QIcon icon;
        for (const auto &prefix : warning ? QStringList{u"Attention"_s, QString()} : QStringList{QString()}) {
            const QString name = v.value(prefix + u"IconName"_s).toString();
            const QDir folder(v.value(u"IconThemePath"_s).toString());
            if (QDir::isAbsolutePath(name) && QFile::exists(name))
                icon = QIcon(name);
            else if (!name.isEmpty() && !folder.path().isEmpty() && folder.isAbsolute())
                for (const auto &p2 : {u".svg"_s, u".png"_s})
                    if (icon.isNull() && folder.exists(name + p2))
                        icon = QIcon(folder.filePath(name + p2));
            if (icon.isNull() && !name.isEmpty())
                icon = QIcon::fromTheme(name);
            if (icon.isNull())
                icon = fromPicture(v.value(prefix + u"IconPixmap"_s));
            if (!icon.isNull())
                break;
        }
        p->icon = icon.isNull() ? QIcon::fromTheme(u"application-x-executable"_s) : icon;
        p->mask = monochrome(p->icon);
        align();
    });
}

void TrayIcons::align()
{
    QList<int> shown;
    for (int i = 0; i < m_programs.size(); ++i)
        if (!m_programs[i].passive)
            shown << i;
    beginResetModel();
    m_shown = shown;
    endResetModel();
    Q_EMIT countEdited();
}

void TrayIcons::invoke(const Program &p, const QString &method_name, const QVariantList &arguments)
{
    auto m = QDBusMessage::createMethodCall(p.service, p.path, ENTRY, method_name);
    m.setArguments(arguments);
    bus().asyncCall(m);
}

bool TrayIcons::monochrome(const QIcon &icon)
{
    const QImage o = icon.pixmap(QSize(32, 32)).toImage().convertToFormat(QImage::Format_ARGB32);
    int least = 255, most = 0, perPoint = 0;
    for (int y = 0; y < o.height(); ++y)
        for (int x = 0; x < o.width(); ++x) {
            const QColor c = o.pixelColor(x, y);
            if (c.alpha() < 128)
                continue;
            const auto [a, b] = std::minmax({c.red(), c.green(), c.blue()});
            if (b - a > 24)
                return false;
            ++perPoint;
            least = std::min(least, a);
            most = std::max(most, b);
        }
    // A solid plate would become a plain square after recoloring
    return perPoint > 0 && most - least <= 48 && perPoint < o.width() * o.height() * 9 / 10;
}

QString TrayIcons::hintLabel(const QVariant &tooltip, QString *headline)
{
    if (tooltip.userType() != qMetaTypeId<QDBusArgument>())
        return {};
    const auto a = tooltip.value<QDBusArgument>();
    if (a.currentType() != QDBusArgument::StructureType)
        return {};
    QString icon, text;
    a.beginStructure();
    a >> icon;
    a.beginArray();
    while (!a.atEnd()) {
        int s = 0, v = 0;
        QByteArray d;
        a.beginStructure();
        a >> s >> v >> d;
        a.endStructure();
    }
    a.endArray();
    a >> *headline >> text;
    a.endStructure();
    static const QRegularExpression markers(u"<[^>]*>"_s);
    return text.remove(markers).simplified().left(200);
}

void TrayIcons::withActivationToken(const Program &p, QWindow *window, const std::function<void()> &co)
{
    auto done = std::make_shared<bool>(false);
    const auto once = [done, co] {
        if (!std::exchange(*done, true))
            co();
    };
    if (!window)
        return once();
    KWaylandExtras::xdgActivationToken(window, QString()).then(this, [this, p, once](const QString &activationToken) {
        if (activationToken.isEmpty())
            return once();
        auto m = QDBusMessage::createMethodCall(p.service, p.path, ENTRY, u"ProvideXdgActivationToken"_s);
        m << activationToken;
        auto *c = new QDBusPendingCallWatcher(bus().asyncCall(m, 500), this);
        connect(c, &QDBusPendingCallWatcher::finished, this, [this, c, once] {
            c->deleteLater();
            if (!c->isError())
                return once();
            // Discord and similar cannot take the activation token, we raise the window ourselves
            Q_EMIT withoutActivationToken();
            QTimer::singleShot(150, this, once);
        });
    });
    QTimer::singleShot(900, this, once);
}

void TrayIcons::click(int line, int x, int y, QWindow *window)
{
    if (line < 0 || line >= m_shown.size())
        return;
    const Program p = m_programs[m_shown[line]];
    if (p.onlyMenu)
        return wantMenu(line, x, y);
    withActivationToken(p, window, [this, p, x, y] { invoke(p, u"Activate"_s, {x, y}); });
}

void TrayIcons::middle(int line, int x, int y)
{
    if (line >= 0 && line < m_shown.size())
        invoke(m_programs[m_shown[line]], u"SecondaryActivate"_s, {x, y});
}

void TrayIcons::wheelTurn(int line, int o)
{
    if (line >= 0 && line < m_shown.size())
        invoke(m_programs[m_shown[line]], u"Scroll"_s, {o * 120, u"vertical"_s});
}

// One menu item: (id, properties, children)
static QVariantMap entry(const QDBusArgument &a, int depth)
{
    int id = 0;
    QVariantMap v;
    QVariantList kids;
    a.beginStructure();
    a >> id >> v;
    a.beginArray();
    while (!a.atEnd()) {
        QDBusVariant d;
        a >> d;
        if (depth < 8 && kids.size() < 200 && d.variant().userType() == qMetaTypeId<QDBusArgument>())
            if (const auto p = entry(d.variant().value<QDBusArgument>(), depth + 1); !p.isEmpty())
                kids << p;
    }
    a.endArray();
    a.endStructure();
    if (depth > 0 && !v.value(u"visible"_s, true).toBool())
        return {};
    QString text = v.value(u"label"_s).toString();
    // Underscore marks a mnemonic, a double one is a literal underscore
    text.replace(u"__"_s, QString(QChar(1))).remove(u'_').replace(QChar(1), u'_');
    return {{u"id"_s, id}, {u"text"_s, text}, {u"pathLine"_s, v.value(u"type"_s).toString() == "separator"_L1}, {u"is_off"_s, !v.value(u"enabled"_s, true).toBool()},
            {u"isChecked"_s, v.value(u"toggle-state"_s).toInt() == 1}, {u"kids"_s, kids}};
}

QVariantList TrayIcons::expand(const QVariant &tiling)
{
    return tiling.userType() == qMetaTypeId<QDBusArgument>() ? entry(tiling.value<QDBusArgument>(), 0).value(u"kids"_s).toList() : QVariantList();
}

void TrayIcons::wantMenu(int line, int x, int y)
{
    if (line < 0 || line >= m_shown.size())
        return;
    const Program p = m_programs[m_shown[line]];
    if (p.menu.isEmpty() || p.menu == "/NO_DBUSMENU"_L1)
        return invoke(p, u"ContextMenu"_s, {x, y});
    auto pred = QDBusMessage::createMethodCall(p.service, p.menu, MENU, u"AboutToShow"_s);
    pred << 0;
    bus().asyncCall(pred);
    auto m = QDBusMessage::createMethodCall(p.service, p.menu, MENU, u"GetLayout"_s);
    m << 0 << -1 << QStringList();
    auto *c = new QDBusPendingCallWatcher(bus().asyncCall(m, 3000), this);
    connect(c, &QDBusPendingCallWatcher::finished, this, [this, c, p, x] {
        c->deleteLater();
        const auto o = c->reply();
        if (o.type() != QDBusMessage::ReplyMessage || o.arguments().size() < 2)
            return;
        if (const auto entries = expand(o.arguments().at(1)); !entries.isEmpty())
            Q_EMIT menu(p.address, entries, x);
    });
}

void TrayIcons::selection(const QString &address, int id, QWindow *window)
{
    for (const Program &p : std::as_const(m_programs))
        if (p.address == address) {
            auto m = QDBusMessage::createMethodCall(p.service, p.menu, MENU, u"Event"_s);
            m << id << u"clicked"_s << QVariant::fromValue(QDBusVariant(0)) << uint(0);
            withActivationToken(p, window, [m] { bus().asyncCall(m); });
        }
}
